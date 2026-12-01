#include "SdlWindow.hpp"

#include <devex/core/Assert.hpp>
#include <devex/core/Log.hpp>
#include <devex/core/Path.hpp>
#include <devex/platform/Platform.hpp>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>

#if !defined(_WIN32) && !defined(__ANDROID__)
#include <sys/utsname.h>
#include <unistd.h>

#include <fstream>
#endif

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#if defined(__ANDROID__)
#include <android/asset_manager_jni.h>
#include <jni.h>
#endif
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace devex::platform {
namespace {

// Key values are USB HID usages, exactly like SDL scancodes, so conversions are plain casts.
static_assert(static_cast<int>(Key::A) == SDL_SCANCODE_A);
static_assert(static_cast<int>(Key::Digit0) == SDL_SCANCODE_0);
static_assert(static_cast<int>(Key::Escape) == SDL_SCANCODE_ESCAPE);
static_assert(static_cast<int>(Key::F12) == SDL_SCANCODE_F12);
static_assert(static_cast<int>(Key::Up) == SDL_SCANCODE_UP);
static_assert(static_cast<int>(Key::KeypadPeriod) == SDL_SCANCODE_KP_PERIOD);
static_assert(static_cast<int>(Key::NonUsBackslash) == SDL_SCANCODE_NONUSBACKSLASH);
static_assert(static_cast<int>(Key::RightSuper) == SDL_SCANCODE_RGUI);

std::atomic<bool> platformExists{false};

// Only one Platform exists at a time, so its live redraw callback can be process-wide.
std::function<void()> liveRedrawCallback;

// A file dialog waiting for its answer. SDL requires the filters to outlive the dialog.
struct PendingDialog
{
    std::vector<std::string> names;
    std::vector<std::string> patterns;
    std::vector<SDL_DialogFileFilter> filters;
    std::string location;
    FileDialogCallback callback;
    std::optional<std::filesystem::path> chosen;
};

// Dialogs answer on any thread; their callbacks run on the polling thread.
std::mutex answeredDialogsMutex;
std::vector<std::unique_ptr<PendingDialog>> answeredDialogs;

void SDLCALL answerDialog(void* userData, const char* const* files, int /*filter*/)
{
    std::unique_ptr<PendingDialog> dialog(static_cast<PendingDialog*>(userData));
    if (files == nullptr)
    {
        DEVEX_LOG_WARNING("The file dialog failed: {}", SDL_GetError());
    }
    else if (files[0] != nullptr)
    {
        dialog->chosen = core::pathFromUtf8(files[0]);
    }
    {
        const std::scoped_lock lock(answeredDialogsMutex);
        answeredDialogs.push_back(std::move(dialog));
    }
    // A thread waiting for events answers it now.
    Platform::wake();
}

bool SDLCALL watchLiveRedraw(void* /*userData*/, SDL_Event* event)
{
    // SDL sends live-resize exposures from the main thread, while pollEvents is blocked.
    if (event->type == SDL_EVENT_WINDOW_EXPOSED && event->window.data1 != 0 && liveRedrawCallback)
    {
        liveRedrawCallback();
    }
    return true;
}

[[nodiscard]] Key toKey(SDL_Scancode scancode) noexcept
{
    if (scancode == SDL_SCANCODE_AC_BACK)
    {
        return Key::Back;
    }
    return static_cast<Key>(scancode);
}

[[nodiscard]] SDL_Scancode toScancode(Key key) noexcept
{
    return static_cast<SDL_Scancode>(key);
}

[[nodiscard]] std::optional<MouseButton> toMouseButton(Uint8 button) noexcept
{
    switch (button)
    {
    case SDL_BUTTON_LEFT:
        return MouseButton::Left;
    case SDL_BUTTON_MIDDLE:
        return MouseButton::Middle;
    case SDL_BUTTON_RIGHT:
        return MouseButton::Right;
    case SDL_BUTTON_X1:
        return MouseButton::X1;
    case SDL_BUTTON_X2:
        return MouseButton::X2;
    default:
        return std::nullopt;
    }
}

[[nodiscard]] std::optional<GamepadButton> toGamepadButton(Uint8 button) noexcept
{
    switch (button)
    {
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return GamepadButton::South;
    case SDL_GAMEPAD_BUTTON_EAST:
        return GamepadButton::East;
    case SDL_GAMEPAD_BUTTON_WEST:
        return GamepadButton::West;
    case SDL_GAMEPAD_BUTTON_NORTH:
        return GamepadButton::North;
    case SDL_GAMEPAD_BUTTON_BACK:
        return GamepadButton::Back;
    case SDL_GAMEPAD_BUTTON_GUIDE:
        return GamepadButton::Guide;
    case SDL_GAMEPAD_BUTTON_START:
        return GamepadButton::Start;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:
        return GamepadButton::LeftStick;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        return GamepadButton::RightStick;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return GamepadButton::LeftShoulder;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return GamepadButton::RightShoulder;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return GamepadButton::DpadUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return GamepadButton::DpadDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return GamepadButton::DpadLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return GamepadButton::DpadRight;
    default:
        return std::nullopt;
    }
}

[[nodiscard]] std::optional<GamepadAxis> toGamepadAxis(Uint8 axis) noexcept
{
    switch (axis)
    {
    case SDL_GAMEPAD_AXIS_LEFTX:
        return GamepadAxis::LeftX;
    case SDL_GAMEPAD_AXIS_LEFTY:
        return GamepadAxis::LeftY;
    case SDL_GAMEPAD_AXIS_RIGHTX:
        return GamepadAxis::RightX;
    case SDL_GAMEPAD_AXIS_RIGHTY:
        return GamepadAxis::RightY;
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
        return GamepadAxis::LeftTrigger;
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
        return GamepadAxis::RightTrigger;
    default:
        return std::nullopt;
    }
}

// The pads that are open, each at the number the application knows it by. A pad keeps its number
// until it is unplugged, and a new one takes the first free number.
std::array<SDL_Gamepad*, gamepadCount> openGamepads{};

[[nodiscard]] std::optional<std::size_t> gamepadSlot(SDL_JoystickID id) noexcept
{
    for (std::size_t slot = 0; slot < openGamepads.size(); ++slot)
    {
        if (openGamepads[slot] != nullptr && SDL_GetGamepadID(openGamepads[slot]) == id)
        {
            return slot;
        }
    }
    return std::nullopt;
}

void openGamepad(SDL_JoystickID id, Input& input)
{
    if (gamepadSlot(id))
    {
        return;
    }
    for (std::size_t slot = 0; slot < openGamepads.size(); ++slot)
    {
        if (openGamepads[slot] == nullptr)
        {
            SDL_Gamepad* const gamepad = SDL_OpenGamepad(id);
            if (gamepad == nullptr)
            {
                DEVEX_LOG_WARNING("Cannot open the gamepad {}: {}", id, SDL_GetError());
                return;
            }
            openGamepads[slot] = gamepad;
            input.setGamepadConnected(slot, true);
            const char* const name = SDL_GetGamepadName(gamepad);
            DEVEX_LOG_INFO("Gamepad {} connected: {}", slot, name != nullptr ? name : "unknown");
            return;
        }
    }
}

void closeGamepad(SDL_JoystickID id, Input& input)
{
    if (const std::optional<std::size_t> slot = gamepadSlot(id))
    {
        SDL_CloseGamepad(openGamepads[*slot]);
        openGamepads[*slot] = nullptr;
        input.setGamepadConnected(*slot, false);
        DEVEX_LOG_INFO("Gamepad {} disconnected", *slot);
    }
}

void closeGamepads(Input& input)
{
    for (std::size_t slot = 0; slot < openGamepads.size(); ++slot)
    {
        if (openGamepads[slot] != nullptr)
        {
            SDL_CloseGamepad(openGamepads[slot]);
            openGamepads[slot] = nullptr;
            input.setGamepadConnected(slot, false);
        }
    }
}

// Devices whose presses and motion are used by the tools instead of gameplay.
struct InputCapture
{
    bool keyboard = false;
    bool mouse = false;
};

// What the tools of the editor read: every key, press and motion, which the game may not see.
void recordToolsInput(const SDL_Event& event, Input& input)
{
    const auto letterOf = [](SDL_Keycode key) -> char { return key >= SDLK_A && key <= SDLK_Z ? static_cast<char>('a' + (key - SDLK_A)) : '\0'; };
    switch (event.type)
    {
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        input.releaseAll();
        break;
    case SDL_EVENT_KEY_DOWN:
        if (event.key.repeat)
        {
            input.repeatKey(toKey(event.key.scancode));
            input.repeatLetter(letterOf(event.key.key));
        }
        else
        {
            input.setKeyDown(toKey(event.key.scancode), true);
            input.pressLetter(letterOf(event.key.key));
        }
        break;
    case SDL_EVENT_KEY_UP:
        input.setKeyDown(toKey(event.key.scancode), false);
        input.releaseLetter(letterOf(event.key.key));
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (const std::optional<MouseButton> button = toMouseButton(event.button.button))
        {
            input.setMouseButtonDown(*button, event.button.down);
        }
        break;
    case SDL_EVENT_MOUSE_MOTION:
        input.moveMouse(math::Vec2{event.motion.x, event.motion.y}, math::Vec2{event.motion.xrel, event.motion.yrel});
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        const float direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
        input.scrollMouse(math::Vec2{event.wheel.x * direction, event.wheel.y * direction});
        break;
    }
    case SDL_EVENT_TEXT_INPUT:
        if (event.text.text != nullptr)
        {
            input.addTypedText(event.text.text);
        }
        break;
    default:
        break;
    }
}

// The size of the window a finger touches, in window coordinates: SDL places fingers from 0 to 1 across it. A finger
// without a window is on the first one.
[[nodiscard]] math::Vec2 touchedWindowSize(SDL_WindowID id) noexcept
{
    SDL_Window* window = SDL_GetWindowFromID(id);
    if (window == nullptr)
    {
        int count = 0;
        SDL_Window** const windows = SDL_GetWindows(&count);
        window = windows != nullptr && count > 0 ? windows[0] : nullptr;
        SDL_free(static_cast<void*>(windows));
    }
    int width = 0;
    int height = 0;
    if (window != nullptr)
    {
        SDL_GetWindowSize(window, &width, &height);
    }
    return math::Vec2{static_cast<float>(width), static_cast<float>(height)};
}

// The window an event happened in, or 0 when it has none.
[[nodiscard]] std::uint32_t eventWindow(const SDL_Event& event) noexcept
{
    if (event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST)
    {
        return event.window.windowID;
    }
    switch (event.type)
    {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        return event.key.windowID;
    case SDL_EVENT_TEXT_INPUT:
        return event.text.windowID;
    case SDL_EVENT_TEXT_EDITING:
        return event.edit.windowID;
    case SDL_EVENT_MOUSE_MOTION:
        return event.motion.windowID;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return event.button.windowID;
    case SDL_EVENT_MOUSE_WHEEL:
        return event.wheel.windowID;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED:
        return event.tfinger.windowID;
    case SDL_EVENT_DROP_FILE:
    case SDL_EVENT_DROP_TEXT:
    case SDL_EVENT_DROP_BEGIN:
    case SDL_EVENT_DROP_COMPLETE:
    case SDL_EVENT_DROP_POSITION:
        return event.drop.windowID;
    default:
        return 0;
    }
}

void dispatchEvent(const SDL_Event& event, Input& input, InputCapture capture,
                   const EventCallback& callback)
{
    switch (event.type)
    {
    case SDL_EVENT_QUIT:
        callback(QuitRequested{});
        break;

    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        callback(WindowCloseRequested{WindowId{event.window.windowID}});
        break;

    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        if (SDL_Window* const window = SDL_GetWindowFromID(event.window.windowID))
        {
            callback(WindowResized{WindowId{event.window.windowID}, detail::windowSize(window),
                                   detail::windowPixelSize(window)});
        }
        break;

    case SDL_EVENT_WINDOW_MINIMIZED:
        callback(WindowMinimized{WindowId{event.window.windowID}});
        break;

    case SDL_EVENT_WINDOW_RESTORED:
        callback(WindowRestored{WindowId{event.window.windowID}});
        break;

    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        callback(WindowFocusChanged{WindowId{event.window.windowID}, true});
        break;

    case SDL_EVENT_WINDOW_FOCUS_LOST:
        // Key releases that happen in another window are never reported to this one.
        input.releaseAll();
        callback(WindowFocusChanged{WindowId{event.window.windowID}, false});
        break;

    case SDL_EVENT_KEY_DOWN: {
        const Key key = toKey(event.key.scancode);
        if (!capture.keyboard)
        {
            // A key held down is repeated by the system, which a field reads to keep erasing.
            if (event.key.repeat)
            {
                input.repeatKey(key);
            }
            else
            {
                input.setKeyDown(key, true);
            }
            // The letter the layout prints on the key, for the shortcuts of text.
            if (event.key.key >= SDLK_A && event.key.key <= SDLK_Z)
            {
                input.pressLetter(static_cast<char>('a' + (event.key.key - SDLK_A)));
            }
        }
        callback(KeyPressed{key, event.key.repeat});
        break;
    }

    case SDL_EVENT_KEY_UP: {
        const Key key = toKey(event.key.scancode);
        input.setKeyDown(key, false);
        callback(KeyReleased{key});
        break;
    }

    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (const std::optional<MouseButton> button = toMouseButton(event.button.button))
        {
            const math::Vec2 position{event.button.x, event.button.y};
            if (event.button.down)
            {
                if (!capture.mouse)
                {
                    input.setMouseButtonDown(*button, true);
                }
                callback(MouseButtonPressed{*button, position});
            }
            else
            {
                input.setMouseButtonDown(*button, false);
                callback(MouseButtonReleased{*button, position});
            }
        }
        break;

    case SDL_EVENT_MOUSE_MOTION: {
        const math::Vec2 position{event.motion.x, event.motion.y};
        const math::Vec2 delta{event.motion.xrel, event.motion.yrel};
        input.moveMouse(position, capture.mouse ? math::Vec2{0.0f} : delta);
        callback(MouseMoved{position, delta});
        break;
    }

    case SDL_EVENT_MOUSE_WHEEL: {
        const float direction = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
        const math::Vec2 delta{event.wheel.x * direction, event.wheel.y * direction};
        if (!capture.mouse)
        {
            input.scrollMouse(delta);
        }
        callback(MouseWheelScrolled{delta});
        break;
    }

    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_CANCELED: {
        const math::Vec2 size = touchedWindowSize(event.tfinger.windowID);
        const math::Vec2 position{event.tfinger.x * size.x, event.tfinger.y * size.y};
        if (event.type == SDL_EVENT_FINGER_DOWN)
        {
            input.pressTouch(event.tfinger.fingerID, position);
        }
        else if (event.type == SDL_EVENT_FINGER_MOTION)
        {
            input.moveTouch(event.tfinger.fingerID, position, math::Vec2{event.tfinger.dx * size.x, event.tfinger.dy * size.y});
        }
        else
        {
            input.releaseTouch(event.tfinger.fingerID, position);
        }
        break;
    }

    case SDL_EVENT_GAMEPAD_ADDED:
        openGamepad(event.gdevice.which, input);
        break;

    case SDL_EVENT_GAMEPAD_REMOVED:
        closeGamepad(event.gdevice.which, input);
        break;

    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (const std::optional<std::size_t> slot = gamepadSlot(event.gbutton.which))
        {
            if (const std::optional<GamepadButton> button = toGamepadButton(event.gbutton.button))
            {
                input.setGamepadButtonDown(*button, *slot, event.gbutton.down);
            }
        }
        break;

    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (const std::optional<std::size_t> slot = gamepadSlot(event.gaxis.which))
        {
            if (const std::optional<GamepadAxis> axis = toGamepadAxis(event.gaxis.axis))
            {
                // SDL reports whole numbers over the range of a signed short.
                input.setGamepadAxis(*axis, *slot, static_cast<float>(event.gaxis.value) / 32767.0f);
            }
        }
        break;

    case SDL_EVENT_TEXT_INPUT:
        if (!capture.keyboard && event.text.text != nullptr)
        {
            input.addTypedText(event.text.text);
        }
        break;

    case SDL_EVENT_DROP_FILE:
        callback(FileDropped{WindowId{event.drop.windowID},
                             event.drop.data != nullptr ? event.drop.data : ""});
        break;

    default:
        break;
    }
}

} // namespace

core::Result<Platform> Platform::create()
{
    if (platformExists.exchange(true))
    {
        return core::makeError(core::ErrorCode::InvalidState, "a Platform instance already exists");
    }

    SDL_SetMainReady();
#ifdef _WIN32
    // The executable's neutral icon group, also replaced when exporting a game's own icon.
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
#endif
    // The gamepads are read once a poll, by pollEvents: when SDL reads them itself, a wait for events
    // wakes every few milliseconds to do so while one is open.
    SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");
    // Gamepads are optional: a machine without one, or without their driver, still runs.
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        platformExists.store(false);
        return core::makeError(core::ErrorCode::Platform, "SDL_Init failed: {}", SDL_GetError());
    }
    if (!SDL_AddEventWatch(&watchLiveRedraw, nullptr))
    {
        SDL_Quit();
        platformExists.store(false);
        return core::makeError(core::ErrorCode::Platform, "cannot watch SDL events: {}",
                               SDL_GetError());
    }

    const int version = SDL_GetVersion();
    DEVEX_LOG_DEBUG("SDL {}.{}.{} initialized with the '{}' video driver",
                    SDL_VERSIONNUM_MAJOR(version), SDL_VERSIONNUM_MINOR(version),
                    SDL_VERSIONNUM_MICRO(version), SDL_GetCurrentVideoDriver());

    Platform platform;
    platform.m_initialized = true;
    return platform;
}

Platform::Platform(Platform&& other) noexcept
    : m_initialized(std::exchange(other.m_initialized, false))
    , m_input(other.m_input)
    , m_toolsInput(other.m_toolsInput)
    , m_trackedWindows(std::move(other.m_trackedWindows))
{
}

Platform& Platform::operator=(Platform&& other) noexcept
{
    if (this != &other)
    {
        shutdown();
        m_initialized = std::exchange(other.m_initialized, false);
        m_input = other.m_input;
        m_toolsInput = other.m_toolsInput;
        m_trackedWindows = std::move(other.m_trackedWindows);
    }
    return *this;
}

Platform::~Platform()
{
    shutdown();
}

void Platform::shutdown() noexcept
{
    if (m_initialized)
    {
        closeGamepads(m_input);
        SDL_RemoveEventWatch(&watchLiveRedraw, nullptr);
        liveRedrawCallback = nullptr;
        {
            // Answers never delivered must not call into an application that is shutting down.
            const std::scoped_lock lock(answeredDialogsMutex);
            answeredDialogs.clear();
        }
        SDL_Quit();
        platformExists.store(false);
        m_initialized = false;
    }
}

void Platform::setTextInput(const Window& window, bool active)
{
    DEVEX_ASSERT(m_initialized);
    SDL_Window* const handle = detail::toSdlWindow(window.m_native);
    if (handle == nullptr || (active == m_textInputActive && (!active || handle == m_textInputWindow)))
    {
        return;
    }
    // Typing goes to one window at a time.
    if (active && m_textInputActive && m_textInputWindow != nullptr)
    {
        static_cast<void>(SDL_StopTextInput(static_cast<SDL_Window*>(m_textInputWindow)));
    }
    // SDL shows the input method of the system over the window while typing is on.
    const bool changed = active ? SDL_StartTextInput(handle) : SDL_StopTextInput(handle);
    if (!changed)
    {
        DEVEX_LOG_WARNING("Cannot turn text input {}: {}", active ? "on" : "off", SDL_GetError());
        return;
    }
    m_textInputActive = active;
    m_textInputWindow = active ? handle : nullptr;
}

bool Platform::isTextInputActive() const noexcept
{
    return m_textInputActive;
}

std::string Platform::clipboardText() const
{
    DEVEX_ASSERT(m_initialized);
    char* const text = SDL_GetClipboardText();
    if (text == nullptr)
    {
        return {};
    }
    std::string result(text);
    SDL_free(text);
    return result;
}

void Platform::setClipboardText(std::string_view text)
{
    DEVEX_ASSERT(m_initialized);
    if (!SDL_SetClipboardText(std::string(text).c_str()))
    {
        DEVEX_LOG_WARNING("Cannot write to the clipboard: {}", SDL_GetError());
    }
}

core::Result<Window> Platform::createWindow(const WindowConfig& config)
{
    DEVEX_ASSERT(m_initialized);

    // Every pixel of the screen. The browser of a phone gets those of the page, as Unity's template does: its screen
    // has two or three times as many, more than its GPU draws in time.
    SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
#if defined(__EMSCRIPTEN__)
    if (isMobile())
    {
        flags = 0;
    }
#endif
    if (config.resizable)
    {
        flags |= SDL_WINDOW_RESIZABLE;
    }
#if !defined(__EMSCRIPTEN__)
    // A browser has no Vulkan: WebGPU draws into the canvas without SDL knowing.
    if (config.vulkan)
    {
        flags |= SDL_WINDOW_VULKAN;
    }
#endif
    if (config.openGl)
    {
        flags |= SDL_WINDOW_OPENGL;
        // What the window keeps is chosen with it: colours encoded in sRGB, as a swapchain of Vulkan, which blend as light,
        // and nothing else, the scene being drawn into images of its own.
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    }
    if (config.hidden)
    {
        flags |= SDL_WINDOW_HIDDEN;
    }
    if (config.fullscreen)
    {
        flags |= SDL_WINDOW_FULLSCREEN;
    }
    if (config.borderless)
    {
        flags |= SDL_WINDOW_BORDERLESS;
    }
    if (config.alwaysOnTop)
    {
        flags |= SDL_WINDOW_ALWAYS_ON_TOP;
    }

    SDL_Window* window =
        SDL_CreateWindow(config.title.c_str(), static_cast<int>(config.width),
                         static_cast<int>(config.height), flags);
    // A phone whose EGL keeps no colours in sRGB still draws, its shaders encoding them.
    if (window == nullptr && config.openGl)
    {
        SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, 0);
        window = SDL_CreateWindow(config.title.c_str(), static_cast<int>(config.width), static_cast<int>(config.height), flags);
    }
    if (window == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "cannot create window '{}': {}",
                               config.title, SDL_GetError());
    }
    return Window(detail::toNativeWindow(window));
}

bool Platform::pollEvents(const EventCallback& callback)
{
    DEVEX_ASSERT(m_initialized);

    m_input.beginFrame();
    m_toolsInput.beginFrame();
    for (auto& [window, tracked] : m_trackedWindows)
    {
        tracked.input.beginFrame();
    }
    const InputCapture capture{m_toolsCaptureKeyboard, m_toolsCaptureMouse};
    // The messages of the system first, which bring the state of some gamepads, then the gamepads,
    // in the order SDL keeps when it reads them itself.
    SDL_PumpEvents();
    SDL_UpdateJoysticks();
    bool any = false;
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        any = true;
        if (const auto tracked = m_trackedWindows.find(WindowId{eventWindow(event)}); tracked != m_trackedWindows.end())
        {
            recordToolsInput(event, tracked->second.input);
            tracked->second.closeRequested = tracked->second.closeRequested || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED;
            continue;
        }
        recordToolsInput(event, m_toolsInput);
        dispatchEvent(event, m_input, capture, callback);
    }

    std::vector<std::unique_ptr<PendingDialog>> answered;
    {
        const std::scoped_lock lock(answeredDialogsMutex);
        answered.swap(answeredDialogs);
    }
    for (const std::unique_ptr<PendingDialog>& dialog : answered)
    {
        if (dialog->callback)
        {
            dialog->callback(std::move(dialog->chosen));
        }
    }
    return any || !answered.empty();
}

bool Platform::waitEvents(std::chrono::milliseconds timeout)
{
    DEVEX_ASSERT(m_initialized);
    {
        const std::scoped_lock lock(answeredDialogsMutex);
        if (!answeredDialogs.empty())
        {
            return true;
        }
    }
    const auto milliseconds = std::clamp<std::chrono::milliseconds::rep>(timeout.count(), 0, std::numeric_limits<Sint32>::max());
    return SDL_WaitEventTimeout(nullptr, static_cast<Sint32>(milliseconds));
}

void Platform::wake()
{
    // An event of the application's own, which pollEvents ignores.
    SDL_Event event{};
    event.type = SDL_EVENT_USER;
    SDL_PushEvent(&event);
}

std::vector<std::string> Platform::preferredLanguages() const
{
    return systemLanguages();
}

std::vector<std::string> systemLanguages()
{
    std::vector<std::string> languages;
    int count = 0;
    SDL_Locale** const locales = SDL_GetPreferredLocales(&count);
    for (int index = 0; locales != nullptr && index < count; ++index)
    {
        const SDL_Locale* const locale = locales[index];
        if (locale != nullptr && locale->language != nullptr)
        {
            languages.push_back(locale->country != nullptr ? std::string(locale->language) + "_" + locale->country
                                                           : std::string(locale->language));
        }
    }
    SDL_free(locales);
    return languages;
}

void Platform::setToolsInputCapture(bool keyboard, bool mouse) noexcept
{
    m_toolsCaptureKeyboard = keyboard;
    m_toolsCaptureMouse = mouse;
}

const Input& Platform::input() const noexcept
{
    return m_input;
}

void Platform::trackWindowInput(WindowId window)
{
    m_trackedWindows.try_emplace(window);
}

void Platform::untrackWindowInput(WindowId window)
{
    m_trackedWindows.erase(window);
}

const Input& Platform::windowInput(WindowId window) const
{
    return m_trackedWindows.at(window).input;
}

bool Platform::takeWindowCloseRequest(WindowId window)
{
    const auto tracked = m_trackedWindows.find(window);
    return tracked != m_trackedWindows.end() && std::exchange(tracked->second.closeRequested, false);
}

const Input& Platform::toolsInput() const noexcept
{
    return m_toolsInput;
}

void Platform::setTextInputArea(const Window& window, math::Vec2 min, math::Vec2 max)
{
    DEVEX_ASSERT(m_initialized);
    if (SDL_Window* const handle = detail::toSdlWindow(window.m_native))
    {
        const SDL_Rect area{static_cast<int>(min.x), static_cast<int>(min.y), static_cast<int>(std::max(max.x - min.x, 1.0f)),
                            static_cast<int>(std::max(max.y - min.y, 1.0f))};
        SDL_SetTextInputArea(handle, &area, 0);
    }
}

void Platform::setCursor(Cursor cursor)
{
    DEVEX_ASSERT(m_initialized);
    if (cursor == m_cursor)
    {
        return;
    }
    m_cursor = cursor;
    // Made once each, and kept until SDL quits.
    static std::array<SDL_Cursor*, 9> made{};
    SDL_Cursor*& shape = made[static_cast<std::size_t>(cursor)];
    if (shape == nullptr)
    {
        SDL_SystemCursor system = SDL_SYSTEM_CURSOR_DEFAULT;
        switch (cursor)
        {
        case Cursor::Arrow:
            system = SDL_SYSTEM_CURSOR_DEFAULT;
            break;
        case Cursor::Text:
            system = SDL_SYSTEM_CURSOR_TEXT;
            break;
        case Cursor::ResizeHorizontal:
            system = SDL_SYSTEM_CURSOR_EW_RESIZE;
            break;
        case Cursor::ResizeVertical:
            system = SDL_SYSTEM_CURSOR_NS_RESIZE;
            break;
        case Cursor::ResizeDiagonalDown:
            system = SDL_SYSTEM_CURSOR_NWSE_RESIZE;
            break;
        case Cursor::ResizeDiagonalUp:
            system = SDL_SYSTEM_CURSOR_NESW_RESIZE;
            break;
        case Cursor::Move:
            system = SDL_SYSTEM_CURSOR_MOVE;
            break;
        case Cursor::Hand:
            system = SDL_SYSTEM_CURSOR_POINTER;
            break;
        case Cursor::NotAllowed:
            system = SDL_SYSTEM_CURSOR_NOT_ALLOWED;
            break;
        }
        shape = SDL_CreateSystemCursor(system);
    }
    if (shape != nullptr)
    {
        SDL_SetCursor(shape);
    }
}

std::filesystem::path Platform::baseDirectory() const
{
    return executableDirectory();
}

std::filesystem::path executableDirectory()
{
#if defined(__ANDROID__)
    // An app has no folder of its own beside its program: the activity extracts the files of the
    // engine (shaders, resources) from the APK into devex/ of its internal storage.
    if (const char* const internal = SDL_GetAndroidInternalStoragePath(); internal != nullptr)
    {
        return core::pathFromUtf8(internal) / "devex";
    }
#endif
    const char* const basePath = SDL_GetBasePath();
    return basePath != nullptr ? core::pathFromUtf8(basePath) : std::filesystem::current_path();
}

#if defined(__ANDROID__)
core::Result<core::MappedFile> mapAndroidAsset(const std::filesystem::path& name)
{
    // The asset manager of the activity, kept for the whole run: SDL does not share its own.
    static AAssetManager* const manager = [] () -> AAssetManager* {
        auto* const environment = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
        auto* const activity = static_cast<jobject>(SDL_GetAndroidActivity());
        if (environment == nullptr || activity == nullptr)
        {
            return nullptr;
        }
        jclass const type = environment->GetObjectClass(activity);
        jmethodID const getAssets = environment->GetMethodID(type, "getAssets", "()Landroid/content/res/AssetManager;");
        jobject const assets = environment->CallObjectMethod(activity, getAssets);
        AAssetManager* const found = AAssetManager_fromJava(environment, environment->NewGlobalRef(assets));
        environment->DeleteLocalRef(assets);
        environment->DeleteLocalRef(type);
        environment->DeleteLocalRef(activity);
        return found;
    }();
    if (manager == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "no asset manager: {}", SDL_GetError());
    }
    const std::string utf8 = core::toUtf8(name);
    AAsset* const asset = AAssetManager_open(manager, utf8.c_str(), AASSET_MODE_RANDOM);
    if (asset == nullptr)
    {
        return core::makeError(core::ErrorCode::NotFound, "the APK has no asset '{}'", utf8);
    }
    off64_t start = 0;
    off64_t length = 0;
    const int descriptor = AAsset_openFileDescriptor64(asset, &start, &length);
    AAsset_close(asset);
    if (descriptor < 0)
    {
        return core::makeError(core::ErrorCode::Io, "the asset '{}' is compressed in the APK", utf8);
    }
    return core::MappedFile::openRegion(descriptor, static_cast<std::uint64_t>(start), static_cast<std::size_t>(length));
}
#endif

namespace {

// The characters a Windows file name cannot hold, taken out of names that come from projects.
[[nodiscard]] std::string cleanFolderName(std::string_view name)
{
    std::string cleaned;
    for (const char character : name)
    {
        if (std::string_view(R"(<>:"/\|?*)").find(character) == std::string_view::npos &&
            static_cast<unsigned char>(character) >= 0x20)
        {
            cleaned.push_back(character);
        }
    }
    while (!cleaned.empty() && (cleaned.back() == ' ' || cleaned.back() == '.'))
    {
        cleaned.pop_back();
    }
    return cleaned;
}

} // namespace

core::Result<std::filesystem::path> userDataDirectory(std::string_view organization, std::string_view application)
{
    const std::string company = cleanFolderName(organization);
    std::string name = cleanFolderName(application);
    if (name.empty())
    {
        name = "Game";
    }
    char* const path = SDL_GetPrefPath(company.c_str(), name.c_str());
    if (path == nullptr)
    {
        return core::makeError(core::ErrorCode::Platform, "no user data directory: {}", SDL_GetError());
    }
    std::filesystem::path directory = core::pathFromUtf8(path);
    SDL_free(path);
    return directory;
}

#if defined(__EMSCRIPTEN__)
namespace {

std::function<void()> userFilesReady;

} // namespace

} // namespace devex::platform

// Called by the page once IndexedDB has given the files of the game.
extern "C" EMSCRIPTEN_KEEPALIVE void devexUserFilesRestored()
{
    if (std::function<void()> ready = std::exchange(devex::platform::userFilesReady, {}))
    {
        ready();
    }
}

// The folder on IDBFS, read from IndexedDB; then one write back at a time, another following when files changed during
// it, and one when the page is hidden, as it is before it closes. Nothing is written back while the files are read: the
// folder is still empty then, and writing it would take from IndexedDB what the player kept. A page hidden while it
// loads, as a tab opened behind the others, writes once the files are there.
EM_JS(void, devexRestoreUserFiles, (const char* folder), {
    const path = UTF8ToString(folder);
    if (typeof IDBFS === 'undefined') {
        _devexUserFilesRestored();
        return;
    }
    FS.mkdirTree(path);
    FS.mount(IDBFS, {}, path);
    const files = {syncing: true, again: false, unread: false};
    Module.devexPersistUserFiles = () => {
        if (files.unread) {
            return;
        }
        if (files.syncing) {
            files.again = true;
            return;
        }
        files.syncing = true;
        FS.syncfs(false, (error) => {
            files.syncing = false;
            if (error) {
                console.warn('What the game keeps cannot be written to IndexedDB: ' + error);
            }
            if (files.again) {
                files.again = false;
                Module.devexPersistUserFiles();
            }
        });
    };
    document.addEventListener('visibilitychange', () => {
        if (document.visibilityState === 'hidden') {
            Module.devexPersistUserFiles();
        }
    });
    FS.syncfs(true, (error) => {
        if (error) {
            // Writing back what could not be read would wipe it out: this game keeps nothing this time.
            console.warn('What the game kept cannot be read from IndexedDB, and nothing is written back to it: ' + error);
            files.unread = true;
        }
        files.syncing = false;
        _devexUserFilesRestored();
        if (files.again && !files.syncing) {
            files.again = false;
            Module.devexPersistUserFiles();
        }
    });
});

EM_JS(void, devexPersistUserFiles, (), {
    if (Module.devexPersistUserFiles) {
        Module.devexPersistUserFiles();
    }
});

// The browser of a phone or a tablet: what it says of itself, or its name; iPadOS calls itself a Mac with fingers.
EM_JS(int, devexMobileBrowser, (), {
    if (typeof navigator === 'undefined') {
        return 0;
    }
    if (navigator.userAgentData && navigator.userAgentData.mobile) {
        return 1;
    }
    if (/Android|iPhone|iPad|iPod|Mobile/i.test(navigator.userAgent || "")) {
        return 1;
    }
    return navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1 ? 1 : 0;
});

// How many fingers the screen of the page takes: SDL knows of a touch screen only once a finger is on it.
EM_JS(int, devexTouchPoints, (), {
    if (typeof navigator !== 'undefined' && navigator.maxTouchPoints) {
        return navigator.maxTouchPoints;
    }
    return typeof window !== 'undefined' && 'ontouchstart' in window ? 1 : 0;
});

namespace devex::platform {
#endif

void restoreUserFiles(const std::filesystem::path& folder, std::function<void()> ready)
{
#if defined(__EMSCRIPTEN__)
    if (!folder.empty())
    {
        userFilesReady = std::move(ready);
        devexRestoreUserFiles(core::toUtf8(folder.lexically_normal()).c_str());
        return;
    }
#else
    static_cast<void>(folder);
#endif
    ready();
}

void persistUserFiles()
{
#if defined(__EMSCRIPTEN__)
    devexPersistUserFiles();
#endif
}

core::Result<std::filesystem::path> userDataLocation(std::string_view organization, std::string_view application)
{
    // Where SDL_GetPrefPath puts the folder, found without making it.
    std::filesystem::path base;
#ifdef _WIN32
    wchar_t* appData = nullptr;
    std::size_t length = 0;
    if (_wdupenv_s(&appData, &length, L"APPDATA") == 0 && appData != nullptr && *appData != L'\0')
    {
        base = std::filesystem::path(appData);
    }
    std::free(appData);
#elif defined(__APPLE__)
    if (const char* const home = std::getenv("HOME"); home != nullptr && *home != '\0')
    {
        base = std::filesystem::path(home) / "Library" / "Application Support";
    }
#elif defined(__ANDROID__)
    // The internal storage of the app, which only the app reads and which leaves with it.
    if (const char* const internal = SDL_GetAndroidInternalStoragePath(); internal != nullptr)
    {
        base = core::pathFromUtf8(internal);
    }
#else
    if (const char* const data = std::getenv("XDG_DATA_HOME"); data != nullptr && *data != '\0')
    {
        base = std::filesystem::path(data);
    }
    else if (const char* const home = std::getenv("HOME"); home != nullptr && *home != '\0')
    {
        base = std::filesystem::path(home) / ".local" / "share";
    }
#endif
    if (base.empty())
    {
        return core::makeError(core::ErrorCode::Platform, "no user data directory");
    }
    const std::string company = cleanFolderName(organization);
    std::string name = cleanFolderName(application);
    if (!company.empty())
    {
        base /= core::pathFromUtf8(company);
    }
    return base / core::pathFromUtf8(name.empty() ? "Game" : name);
}

bool isWindowedApplication() noexcept
{
#ifdef _WIN32
    // The subsystem of the running image, read from its header in memory.
    const auto* const base = reinterpret_cast<const std::byte*>(GetModuleHandleW(nullptr));
    if (base == nullptr)
    {
        return false;
    }
    const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    return nt->OptionalHeader.Subsystem == IMAGE_SUBSYSTEM_WINDOWS_GUI;
#elif defined(__ANDROID__)
    return false;
#else
    // Started from the desktop, nothing reads what it writes.
    return isatty(STDERR_FILENO) == 0;
#endif
}

#ifdef _WIN32
namespace {

// The terminal this program was started from, which it keeps.
bool usesParentTerminal = false;
// The terminal it opened for itself. Closing it ends the program: Windows leaves no choice.
bool ownsTerminal = false;
bool hasWindowlessConsole = false;

[[nodiscard]] bool isRedirected(DWORD stream) noexcept
{
    const HANDLE handle = GetStdHandle(stream);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
    {
        return false;
    }
    const DWORD type = GetFileType(handle);
    return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
}

// What the program prints goes to this device, unless it goes to a file or a pipe.
void printTo(const char* device)
{
    std::FILE* reopened = nullptr;
    if (!isRedirected(STD_OUTPUT_HANDLE))
    {
        static_cast<void>(freopen_s(&reopened, device, "w", stdout));
    }
    if (!isRedirected(STD_ERROR_HANDLE))
    {
        static_cast<void>(freopen_s(&reopened, device, "w", stderr));
    }
}

// Each console program a windowed one starts would open a window. They share a console without any instead: Windows
// only makes one for a new process, which can go once this one shares it.
void attachWindowlessConsole()
{
    std::array<wchar_t, MAX_PATH> system{};
    const UINT length = GetSystemDirectoryW(system.data(), MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
    {
        return;
    }
    // By its full path: double-clicking a project starts the editor in its folder, where a cmd.exe could wait.
    const std::wstring program = std::wstring(system.data(), length) + L"\\cmd.exe";
    std::wstring line = L"cmd.exe /d /c pause";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION child{};
    if (CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, system.data(), &startup, &child) == FALSE)
    {
        DEVEX_LOG_WARNING("Console programs may open windows: cmd.exe does not start");
        return;
    }
    // Its console exists once it has started: a moment.
    for (int attempt = 0; attempt < 400 && !hasWindowlessConsole; ++attempt)
    {
        hasWindowlessConsole = AttachConsole(child.dwProcessId) != FALSE;
        if (!hasWindowlessConsole)
        {
            Sleep(5);
        }
    }
    TerminateProcess(child.hProcess, 0);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    if (!hasWindowlessConsole)
    {
        DEVEX_LOG_WARNING("Console programs may open windows: no console to share");
    }
}

} // namespace
#endif

void useParentTerminal()
{
#ifdef _WIN32
    if (isWindowedApplication() && !usesParentTerminal && AttachConsole(ATTACH_PARENT_PROCESS) != FALSE)
    {
        usesParentTerminal = true;
        printTo("CONOUT$");
    }
#endif
}

void setTouchEmulation(bool mouseFromTouch, bool touchFromMouse)
{
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, mouseFromTouch ? "1" : "0");
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, touchFromMouse ? "1" : "0");
}

bool hasTouchScreen() noexcept
{
#if defined(__EMSCRIPTEN__)
    static const bool touch = devexTouchPoints() > 0;
    if (touch)
    {
        return true;
    }
#endif
    int count = 0;
    SDL_TouchID* const devices = SDL_GetTouchDevices(&count);
    SDL_free(static_cast<void*>(devices));
    return count > 0;
}

bool isMobile() noexcept
{
#if defined(__ANDROID__)
    return true;
#elif defined(__EMSCRIPTEN__)
    static const bool mobile = devexMobileBrowser() != 0;
    return mobile;
#else
    return false;
#endif
}

void keepScreenOn(bool on) noexcept
{
    // SDL keeps the screen on by itself while a window is open.
    static_cast<void>(on ? SDL_DisableScreenSaver() : SDL_EnableScreenSaver());
}

void showTerminal(bool shown)
{
#ifdef _WIN32
    if (!isWindowedApplication() || usesParentTerminal)
    {
        return;
    }
    if (shown && !ownsTerminal)
    {
        if (hasWindowlessConsole)
        {
            FreeConsole();
            hasWindowlessConsole = false;
        }
        if (AllocConsole() == FALSE)
        {
            DEVEX_LOG_WARNING("Cannot open a terminal: error {}", GetLastError());
            attachWindowlessConsole();
            return;
        }
        ownsTerminal = true;
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleTitleW(L"Devex log");
        // Ctrl+C there copies or does nothing: it does not end the editor, and work with it. The close button goes where it can.
        SetConsoleCtrlHandler(nullptr, TRUE);
        if (const HMENU menu = GetSystemMenu(GetConsoleWindow(), FALSE); menu != nullptr)
        {
            DeleteMenu(menu, SC_CLOSE, MF_BYCOMMAND);
        }
        printTo("CONOUT$");
    }
    else if (!shown && !hasWindowlessConsole)
    {
        if (ownsTerminal)
        {
            printTo("NUL");
            FreeConsole();
            ownsTerminal = false;
        }
        attachWindowlessConsole();
    }
#else
    static_cast<void>(shown);
#endif
}

bool terminalClosesWithProgram() noexcept
{
#ifdef _WIN32
    if (isWindowedApplication())
    {
        return false;
    }
    std::array<DWORD, 2> processes{};
    return GetConsoleProcessList(processes.data(), static_cast<DWORD>(processes.size())) == 1;
#else
    return false;
#endif
}

std::filesystem::path documentsDirectory()
{
    const char* const folder = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
    return folder != nullptr ? core::pathFromUtf8(folder) : std::filesystem::path{};
}

void showErrorMessage(std::string_view title, std::string_view message)
{
    const std::string caption(title);
    const std::string text(message);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, caption.c_str(), text.c_str(), nullptr);
}

bool askAboutError(std::string_view title, std::string_view message, std::string_view action)
{
    const std::string caption(title);
    const std::string text(message);
    const std::string actionText(action);
    constexpr int chosen = 1;
    const std::array<SDL_MessageBoxButtonData, 2> buttons{
        SDL_MessageBoxButtonData{.flags = SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, .buttonID = 0, .text = "Close"},
        SDL_MessageBoxButtonData{.flags = 0, .buttonID = chosen, .text = actionText.c_str()},
    };
    const SDL_MessageBoxData box{
        .flags = SDL_MESSAGEBOX_ERROR | SDL_MESSAGEBOX_BUTTONS_RIGHT_TO_LEFT,
        .window = nullptr,
        .title = caption.c_str(),
        .message = text.c_str(),
        .numbuttons = action.empty() ? 1 : 2,
        .buttons = buttons.data(),
        .colorScheme = nullptr,
    };
    int answer = 0;
    return SDL_ShowMessageBox(&box, &answer) && answer == chosen;
}

namespace {

// The name of the system and its version.
[[nodiscard]] std::string operatingSystem()
{
#ifdef _WIN32
    // GetVersionEx answers what the program declares it knows, not what the machine runs.
    using GetVersionFunction = LONG(WINAPI*)(OSVERSIONINFOW*);
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const auto getVersion = ntdll != nullptr
                                ? reinterpret_cast<GetVersionFunction>(reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlGetVersion")))
                                : nullptr;
    OSVERSIONINFOW version{};
    version.dwOSVersionInfoSize = sizeof(version);
    if (getVersion != nullptr && getVersion(&version) == 0)
    {
        return std::format("Windows {}.{}, build {}", version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber);
    }
    return "Windows";
#elif defined(__ANDROID__)
    return "Android";
#else
    std::string name = SDL_GetPlatform();
    std::ifstream release("/etc/os-release");
    for (std::string line; std::getline(release, line);)
    {
        if (line.starts_with("PRETTY_NAME="))
        {
            name = line.substr(12);
            std::erase(name, '"');
            break;
        }
    }
    if (utsname kernel{}; uname(&kernel) == 0)
    {
        name += std::format(", kernel {}", kernel.release);
    }
    return name;
#endif
}

} // namespace

std::string Platform::describeMachine() const
{
    DEVEX_ASSERT(m_initialized);
    const char* const video = SDL_GetCurrentVideoDriver();
    const char* const audio = SDL_GetCurrentAudioDriver();
    std::string report = std::format("System: {}\nProcessor: {} logical cores, {} MiB of memory\nVideo driver: {}\nAudio driver: {}\n",
                                     operatingSystem(), SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM(),
                                     video != nullptr ? video : "none", audio != nullptr ? audio : "not started");
    for (const char* const name : {"XDG_SESSION_TYPE", "XDG_CURRENT_DESKTOP"})
    {
        if (const char* const value = SDL_getenv(name); value != nullptr)
        {
            report += std::format("{}: {}\n", name, value);
        }
    }
    int displayCount = 0;
    SDL_DisplayID* const displays = SDL_GetDisplays(&displayCount);
    for (int index = 0; index < displayCount; ++index)
    {
        const SDL_DisplayMode* const mode = SDL_GetDesktopDisplayMode(displays[index]);
        const char* const name = SDL_GetDisplayName(displays[index]);
        report += std::format("Display: {}, {}x{} at {:.0f} Hz, scale {:.2f}\n", name != nullptr ? name : "unnamed",
                              mode != nullptr ? mode->w : 0, mode != nullptr ? mode->h : 0,
                              mode != nullptr ? mode->refresh_rate : 0.0f, SDL_GetDisplayContentScale(displays[index]));
    }
    SDL_free(displays);
    return report;
}

core::Result<std::filesystem::path> Platform::userDataDirectory(std::string_view application) const
{
    return platform::userDataDirectory("Devex", application);
}

core::Result<void> Platform::openPath(const std::filesystem::path& path)
{
    std::string url = "file:///" + core::toUtf8(path.lexically_normal());
    std::ranges::replace(url, '\\', '/');
    return openUrl(url);
}

core::Result<void> Platform::openUrl(const std::string& url)
{
    if (!SDL_OpenURL(url.c_str()))
    {
        return core::makeError(core::ErrorCode::Platform, "cannot open '{}': {}", url, SDL_GetError());
    }
    return {};
}

void Platform::showFileDialog(const Window& parent, const FileDialog& dialog, FileDialogCallback callback)
{
    DEVEX_ASSERT(m_initialized);
    auto pending = std::make_unique<PendingDialog>();
    for (const FileFilter& filter : dialog.filters)
    {
        pending->names.push_back(filter.name);
        pending->patterns.push_back(filter.extensions);
    }
    for (std::size_t index = 0; index < pending->names.size(); ++index)
    {
        pending->filters.push_back({pending->names[index].c_str(), pending->patterns[index].c_str()});
    }
    pending->location = core::toUtf8(dialog.defaultLocation);
    pending->callback = std::move(callback);

    SDL_Window* const window = detail::toSdlWindow(parent.m_native);
    const char* const location = pending->location.empty() ? nullptr : pending->location.c_str();
    const auto filterCount = static_cast<int>(pending->filters.size());
    const SDL_DialogFileFilter* const filters = pending->filters.empty() ? nullptr : pending->filters.data();
    // Owned by answerDialog from here on.
    PendingDialog* const userData = pending.release();
    switch (dialog.type)
    {
    case FileDialogType::OpenFile:
        SDL_ShowOpenFileDialog(&answerDialog, userData, window, filters, filterCount, location, false);
        break;
    case FileDialogType::SaveFile:
        SDL_ShowSaveFileDialog(&answerDialog, userData, window, filters, filterCount, location);
        break;
    case FileDialogType::OpenFolder:
        SDL_ShowOpenFolderDialog(&answerDialog, userData, window, location, false);
        break;
    }
}

std::string Platform::keyName(Key key) const
{
    DEVEX_ASSERT(m_initialized);
    return SDL_GetScancodeName(toScancode(key));
}

std::string Platform::keyLabel(Key key) const
{
    DEVEX_ASSERT(m_initialized);
    const SDL_Keycode keycode = SDL_GetKeyFromScancode(toScancode(key), SDL_KMOD_NONE, false);
    return SDL_GetKeyName(keycode);
}

core::Result<std::span<const char* const>> Platform::vulkanInstanceExtensions() const
{
    DEVEX_ASSERT(m_initialized);
    Uint32 count = 0;
    const char* const* extensions = SDL_Vulkan_GetInstanceExtensions(&count);
    // Before any window of Vulkan, some systems want the loader loaded first.
    if (extensions == nullptr && SDL_Vulkan_LoadLibrary(nullptr))
    {
        extensions = SDL_Vulkan_GetInstanceExtensions(&count);
    }
    if (extensions == nullptr)
    {
        return core::makeError(core::ErrorCode::Unsupported,
                               "Vulkan is unavailable for SDL windows: {}", SDL_GetError());
    }
    return std::span<const char* const>(extensions, count);
}

void Platform::setLiveRedrawCallback(std::function<void()> callback)
{
    DEVEX_ASSERT(m_initialized);
    liveRedrawCallback = std::move(callback);
}

void sleepPrecise(std::chrono::nanoseconds duration)
{
    if (duration.count() > 0)
    {
        SDL_DelayPrecise(static_cast<Uint64>(duration.count()));
    }
}

} // namespace devex::platform
