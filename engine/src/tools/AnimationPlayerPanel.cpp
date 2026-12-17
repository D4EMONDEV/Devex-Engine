// The Animation panel over an AnimationPlayer, as the bottom panel of Godot: its animations, their tracks on a timeline, and
// the keys, which are chosen, dragged, copied and given their values here. What it changes goes through AnimationEditing.
#include "AnimationPanels.hpp"
#include "EditorLanguage.hpp"
#include "TimelineUi.hpp"
#include "ToolsState.hpp"

#include <devex/animation/AnimationPlayers.hpp>
#include <devex/core/Log.hpp>
#include <devex/scene/AnimationComponents.hpp>
#include <devex/scene/ComponentRegistry.hpp>
#include <devex/scene/InstanceShaderParameters.hpp>
#include <devex/tools/SceneCommands.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace devex::tools::detail {

using asset::AnimationKey;
using asset::AnimationLoop;
using asset::AnimationTrack;
using asset::AnimationTrackKind;
using asset::AnimationValueKind;
using asset::KeyCurve;
using asset::LibraryAnimation;
using scene::AnimationPlayer;
using scene::Entity;
using scene::UiRect;
using namespace rects;
using Button = PanelButton;

namespace {

constexpr std::uint32_t animationPlayerSurface = 27;

constexpr std::array<std::string_view, 3> loopLabels{"Once", "Loop", "Ping-Pong"};

// The curves of the list of a key: straight, held, through the keys, then the easing curves of tweens.
[[nodiscard]] std::vector<std::string> curveNames()
{
    std::vector<std::string> names{"linear", "step", "smooth"};
    for (std::size_t index = 1; index < math::easeNames.size(); ++index)
    {
        names.emplace_back(math::easeNames[index]);
    }
    return names;
}

// The field of a track, in the types registered now; null for a uniform, or for a type whose code is not loaded.
[[nodiscard]] const reflection::FieldInfo* fieldOf(const AnimationTrack& track)
{
    const std::size_t dot = track.field.find('.');
    const scene::ComponentType* const type = scene::componentRegistry().find(std::string_view(track.field).substr(0, dot));
    return type != nullptr && dot != std::string::npos ? type->type->findField(std::string_view(track.field).substr(dot + 1)) : nullptr;
}

// What a track changes, in words: "Position", or the name of a uniform as the shader writes it.
[[nodiscard]] std::string fieldLabel(const AnimationTrack& track)
{
    if (const std::size_t slash = track.field.rfind('/'); slash != std::string::npos)
    {
        return track.field.substr(slash + 1);
    }
    const std::size_t dot = track.field.find('.');
    return displayName(dot == std::string::npos ? std::string_view(track.field) : std::string_view(track.field).substr(dot + 1));
}

// A property of an entity that can be animated: how the list names it, and how tracks do.
struct Property
{
    std::string label;
    std::string path;
};

[[nodiscard]] std::vector<Property> propertiesOf(scene::Scene& edited, Entity entity)
{
    std::vector<Property> properties;
    for (const scene::ComponentType& type : scene::componentRegistry().types())
    {
        if (type.type == nullptr || type.name() == "AnimationPlayer" || type.find(edited, entity) == nullptr)
        {
            continue;
        }
        for (const reflection::FieldInfo& field : type.type->fields)
        {
            std::string path = std::format("{}.{}", type.name(), field.name);
            if (!field.hidden && !field.runtime && animation::fieldState(edited, entity, path))
            {
                properties.push_back({std::format("{}  ·  {}", type.name(), editorText(displayName(field.name))), std::move(path)});
            }
        }
    }
    return properties;
}

} // namespace

struct AnimationPlayerUi : TimelineUi
{
    AnimationPlayerUi()
        : TimelineUi(animationPlayerSurface)
    {
        nameLetters = 19.0f;
    }

    struct Row
    {
        Entity row;
        Entity enabled;
        Entity name;
        Entity keys;
    };

    bool built = false;
    float builtFont = 0.0f;
    Entity bar;
    Entity name;
    Button pin;
    Button clips;
    Entity animationBox;
    Entity animationList;
    Entity renameBox;
    Entity renameField;
    bool renaming = false;
    bool renamingStarted = false;
    Button more;
    Button play;
    Button stop;
    Button record;
    Entity timeField;
    Entity lengthLabel;
    Entity lengthField;
    Entity stepLabel;
    Entity stepField;
    Entity loopBox;
    Entity loopList;

    Entity keyBar;
    Entity propertyBox;
    Entity propertyList;
    std::vector<Property> properties;
    Button addTrack;
    Entity keySeparator;
    Entity keyTime;
    std::array<Entity, 4> keyNumbers{};
    Entity keyToggleBox;
    Entity keyToggle;
    Entity keyTextBox;
    Entity keyText;
    Entity keyChoiceBox;
    Entity keyChoice;
    Entity keySwatchBox;
    Entity keySwatch;
    Entity keyAmount;
    Entity curveBox;
    Entity curveList;
    Button removeKey;
    Entity keyCount;

    Entity message;
    Entity createRow;
    Button create;

    std::vector<Row> rows;
    std::string shownTracks;
    // What is past the end of the animation, and the box that chooses keys.
    Entity beyond;
    Entity chooser;
    Entity hint;

    Entity animationMenu;
    Button newItem;
    Button duplicateItem;
    Button renameItem;
    Button removeItem;
    Button autoplayItem;
    // The kinds of tracks that are not about a property.
    Entity kindMenu;
    Button addEvents;
    Button addSounds;
    Button addClips;
    Entity trackMenu;
    Button addKeyItem;
    Button pasteItem;
    Button removeTrackItem;
    // The track and the time the menu of the tracks opened on.
    std::optional<std::size_t> menuTrack;
    float menuTime = 0.0f;

    // The animation before the change under way, recorded as one step once nothing holds it.
    std::optional<LibraryAnimation> before;
    std::string changing;
    // The keys dragged, as they were when the drag began, and the one under the pointer.
    std::vector<KeyRef> dragged;
    float grabbedAt = 0.0f;
    float grabbedTime = 0.0f;
    bool dragging = false;
    bool moved = false;
    bool scrubbing = false;
    float viewDuration = 1.0f;
    std::optional<math::Vec2> choosingFrom;
    std::vector<asset::AssetId> choiceAssets;
    std::vector<std::string> choiceNames;
    std::optional<bool> shownPlaying;

    void build(EditorUiKit& kit);
    void buildRows(EditorUiKit& kit, const ToolsState& state, const scene::Scene& edited, const LibraryAnimation& animation);
    void syncRows(const ToolsState& state, const LibraryAnimation& animation);
    void syncBar(const ToolsState& state, EditorUiKit& kit, const scene::Scene& edited, Entity entity, const LibraryAnimation* animation, bool live);
    void syncKey(const ToolsState& state, const scene::Scene& edited, const LibraryAnimation& animation, bool editable);
    void fillChoices(const ToolsState& state, const scene::Scene& edited, const AnimationTrack& track, const AnimationKey& key);
    void say(std::string sentence, bool withBar, bool canCreate);

    void update(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, core::Duration delta);
    void answerBar(ToolsState& state, scene::Scene& edited, Entity entity, bool live);
    void answerKey(ToolsState& state, const scene::Scene& edited);
    void answerTracks(ToolsState& state, scene::Scene& edited, Entity entity, float duration, bool live);
    void answerKeyboard(ToolsState& state);
    // The animation to change now, as one step with the changes before it while something holds them.
    [[nodiscard]] LibraryAnimation* changeLive(ToolsState& state, std::string_view description);
    void addKeyAt(ToolsState& state, scene::Scene& edited, std::size_t track, float seconds);
    void show(Entity entity, bool visible);
    // The row of the tracks at a height, and the key of it near a time.
    [[nodiscard]] std::optional<std::size_t> rowAt(float y);
    [[nodiscard]] std::optional<std::size_t> keyNear(const AnimationTrack& track, float seconds) const;
};

void AnimationPlayerUi::show(Entity entity, bool visible)
{
    scene().get<UiRect>(entity).visible = visible;
}

void AnimationPlayerUi::build(EditorUiKit& kit)
{
    clearPanel();
    built = true;
    builtFont = font;
    rows.clear();
    shownTracks.clear();
    shownPlaying.reset();
    panel.setKeyboardNavigation(false);

    const ThemeColors& colors = themeColors();
    const float side = margin();
    const float tall = std::round(font * 1.85f);
    const float iconSize = std::round(font * 1.2f);
    const auto number = [&](Entity parent, float letters, scene::UiNumberField settings, std::string hint_) {
        const Entity made = numberBox(parent, {}, colors.textDim, settings);
        UiRect& rect = scene().get<UiRect>(made);
        rect.anchorMin = {0.0f, 0.5f};
        rect.anchorMax = {0.0f, 0.5f};
        rect.offsetMin = {0.0f, -tall * 0.5f};
        rect.offsetMax = {std::round(font * letters), tall * 0.5f};
        tooltip(made, std::move(hint_));
        return made;
    };
    const auto label = [&](Entity parent, const char* value) {
        return text(parent, middle({std::ceil(kit.textWidth(EditorUiKit::regularFont(), value, font)) + 2.0f, tall}), value, "dim");
    };
    const auto strip = [&](const char* called, float top) {
        const Entity made = add({}, called, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 0.0f}, .offsetMin = {side, top}, .offsetMax = {-side, top + barHeight()}});
        scene().add<scene::UiLayout>(made, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .spacing = font * 0.5f, .align = scene::TextAlign::Left});
        return made;
    };

    // The player, its animations, and how the one shown plays.
    bar = strip("Bar", 0.0f);
    scene().get<scene::UiImage>(icon(kit, bar, middle({iconSize, iconSize}), Icon::Clapperboard, {})).color = linearColor(colors.animation);
    name = asWritten(text(bar, middle({font * 6.0f, tall}), "", "text", true));
    pin = button(kit, bar, Icon::Pin, "", "button", 0.0f, tall);
    tooltip(pin.entity, "Keeps this AnimationPlayer in the panel, whatever is selected");
    clips = button(kit, bar, Icon::Bone, "", "button", 0.0f, tall);
    tooltip(clips.entity, "Shows the clips of the Animator of the entity");
    animationBox = add(bar, "Animation", middle({font * 11.0f, tall}));
    animationList = asWritten(choice(animationBox));
    tooltip(animationList, "The animation shown, among those of the file of the AnimationPlayer");
    renameBox = add(bar, "Rename", middle({font * 11.0f, tall}));
    renameField = textField(renameBox, "Name");
    more = button(kit, bar, Icon::Ellipsis, "", "button", 0.0f, tall);
    tooltip(more.entity, "New, duplicate, rename or delete animations");
    play = button(kit, bar, Icon::Play, "", "button", 0.0f, tall);
    stop = button(kit, bar, Icon::Square, "", "button", 0.0f, tall);
    tooltip(stop.entity, "Goes back to the start, and shows the scene as it is");
    record = button(kit, bar, Icon::Circle, "", "button", 0.0f, tall);
    tooltip(record.entity, "Record: every property changed in the viewport or in the inspector takes a key at the playhead. Without it, only those that "
                           "already have a track do.");
    timeField = number(bar, 5.5f, {.minValue = 0.0f, .maxValue = 3600.0f, .dragSpeed = 0.01f, .decimals = 3, .format = "{} s"}, "Where the playhead is");
    lengthLabel = label(bar, "Length");
    lengthField = number(bar, 5.5f, {.minValue = 0.01f, .maxValue = 3600.0f, .dragSpeed = 0.01f, .decimals = 3, .format = "{} s"}, "How long the animation is");
    stepLabel = label(bar, "Snap");
    stepField = number(bar, 5.0f, {.minValue = 0.0f, .maxValue = 60.0f, .dragSpeed = 0.005f, .decimals = 4, .format = "{} s"},
                       "What the playhead and the keys snap to; Ctrl leaves them free, and so does 0");
    loopBox = add(bar, "Loop", middle({font * 7.5f, tall}));
    loopList = choice(loopBox, {std::string(loopLabels[0]), std::string(loopLabels[1]), std::string(loopLabels[2])});
    tooltip(loopList, "Whether the animation starts again at its end, or plays back and forth");

    // What adds tracks, and the keys chosen.
    keyBar = strip("Keys", barHeight());
    propertyBox = add(keyBar, "Property", middle({font * 14.0f, tall}));
    propertyList = asWritten(choice(propertyBox));
    tooltip(propertyList, "Animates a property of the entity selected, from a key at the playhead. The diamonds of the inspector do the same.");
    addTrack = button(kit, keyBar, Icon::Plus, "Track", "button", 0.0f, tall);
    tooltip(addTrack.entity, "Adds a track of events, of sounds or of clips");
    keySeparator = add(keyBar, "Line", middle({1.0f, std::round(font * 1.3f)}), "separator");
    scene().add<scene::UiImage>(keySeparator);
    keyTime = number(keyBar, 5.5f, {.minValue = 0.0f, .maxValue = 3600.0f, .dragSpeed = 0.01f, .decimals = 3, .format = "{} s"}, "When the key is");
    for (Entity& component : keyNumbers)
    {
        component = number(keyBar, 5.0f, {.dragSpeed = 0.01f, .decimals = 3}, "The value of the key");
    }
    keyToggleBox = add(keyBar, "On", middle({std::round(font * 1.3f) + font * 2.0f, tall}));
    keyToggle = toggle(keyToggleBox);
    keyTextBox = add(keyBar, "Text", middle({font * 11.0f, tall}));
    keyText = textField(keyTextBox, "Name");
    keyChoiceBox = add(keyBar, "Choice", middle({font * 13.0f, tall}));
    keyChoice = asWritten(choice(keyChoiceBox));
    keySwatchBox = add(keyBar, "Colour", middle({font * 9.0f, tall}));
    keySwatch = swatch(kit, keySwatchBox, true);
    keyAmount = number(keyBar, 6.0f, {.minValue = -1.0f, .maxValue = 60.0f, .dragSpeed = 0.01f, .decimals = 2}, "");
    curveBox = add(keyBar, "Curve", middle({font * 14.0f, tall}));
    curveList = choice(curveBox, [] {
        std::vector<std::string> labels;
        for (const std::string& curve : curveNames())
        {
            labels.push_back(displayName(curve));
        }
        return labels;
    }());
    tooltip(curveList, "How the value goes from this key to the next one");
    removeKey = button(kit, keyBar, Icon::Trash, "", "button", 0.0f, tall);
    tooltip(removeKey.entity, "Removes the keys chosen (Delete)");
    keyCount = text(keyBar, middle({font * 9.0f, tall}), "", "dim");

    // Their colours say more than the style does: red while it records, lit while it is pinned.
    for (const Button& shown : {pin, record})
    {
        scene().get<UiRect>(shown.icon).style.clear();
    }

    const float below = barHeight() * 2.0f;
    message = text({}, UiRect{.anchorMin = {0.0f, 0.5f}, .anchorMax = {1.0f, 0.5f}, .offsetMin = {side, -font * 2.0f}, .offsetMax = {-side, font * 0.5f}}, "", "dim",
                   false, scene::TextAlign::Center);
    scene().get<scene::UiText>(message).wrap = true;
    createRow = add({}, "Create", UiRect{.anchorMin = {0.0f, 0.5f}, .anchorMax = {1.0f, 0.5f}, .offsetMin = {side, font * 0.8f}, .offsetMax = {-side, font * 3.0f}});
    scene().add<scene::UiLayout>(createRow, scene::UiLayout{.kind = scene::UiLayoutKind::Row, .align = scene::TextAlign::Center});
    create = button(kit, createRow, Icon::Plus, "New Animations", "button", 0.0f, tall);
    tooltip(create.entity, "Writes a file of animations next to the scene, and gives it to the AnimationPlayer");

    buildTimeline(below);
    beyond = add(timeline, "Beyond", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}});
    scene().add<scene::UiImage>(beyond, scene::UiImage{.color = {0.0f, 0.0f, 0.0f, colors.dark ? 0.28f : 0.08f}, .raycastTarget = false});
    chooser = add(timeline, "Chooser", UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}, .visible = false});
    math::Vec4 tint = linearColor(colors.accent);
    tint.w = 0.25f;
    scene().add<scene::UiImage>(chooser, scene::UiImage{.color = tint, .raycastTarget = false});
    hint = text(timeline, whole(math::Vec4{side, rulerHeight(), side, 0.0f}),
                "Add a property above, press the diamond of one in the inspector, or record and move things.", "dim", false, scene::TextAlign::Center);

    animationMenu = menu("Animations", font * 11.0f);
    newItem = menuItem(kit, animationMenu, Icon::Plus, "New Animation");
    duplicateItem = menuItem(kit, animationMenu, Icon::CopyPlus, "Duplicate");
    renameItem = menuItem(kit, animationMenu, Icon::Pencil, "Rename");
    removeItem = menuItem(kit, animationMenu, Icon::Trash, "Delete");
    static_cast<void>(menuSeparator(animationMenu));
    autoplayItem = menuItem(kit, animationMenu, Icon::Check, "Play on Start");
    tooltip(autoplayItem.entity, "The AnimationPlayer plays this animation when it appears in the game");
    fitMenu(animationMenu, font * 12.0f);
    kindMenu = menu("New track", font * 9.0f);
    addEvents = menuItem(kit, kindMenu, Icon::Code, "Events");
    tooltip(addEvents.entity, "A track of names the code hears in OnAnimationEvent");
    addSounds = menuItem(kit, kindMenu, Icon::Volume, "Sounds");
    tooltip(addSounds.entity, "A track of sounds, heard from the entity selected");
    addClips = menuItem(kit, kindMenu, Icon::Film, "Clips");
    tooltip(addClips.entity, "A track that plays the clips of the Animator selected, or the animations of another AnimationPlayer");
    fitMenu(kindMenu, font * 9.0f);
    trackMenu = menu("Track", font * 13.0f);
    addKeyItem = menuItem(kit, trackMenu, Icon::Plus, "Add Key Here");
    pasteItem = menuItem(kit, trackMenu, Icon::ClipboardPaste, "Paste Keys Here", "Ctrl+V");
    removeTrackItem = menuItem(kit, trackMenu, Icon::Trash, "Delete Track");
    fitMenu(trackMenu, font * 13.0f);
    buildColorPopup();
}

void AnimationPlayerUi::say(std::string sentence, bool withBar, bool canCreate)
{
    show(message, true);
    show(createRow, canCreate);
    show(timeline, false);
    show(keyBar, false);
    show(bar, withBar);
    setText(message, std::move(sentence));
}

void AnimationPlayerUi::buildRows(EditorUiKit& kit, const ToolsState& state, const scene::Scene& edited, const LibraryAnimation& animation)
{
    const AnimationEditor& editor = state.animationEditor;
    // What the rows say: made again when it changes.
    std::string wanted;
    for (std::size_t index = 0; index < animation.tracks.size(); ++index)
    {
        const AnimationTrack& track = animation.tracks[index];
        const bool found = index < editor.targets.size() && editor.targets[index].found;
        wanted += std::format("{}|{}|{}|{};", static_cast<int>(track.kind), track.target, track.field, found);
    }
    if (wanted == shownTracks && rows.size() == animation.tracks.size())
    {
        return;
    }
    const math::Vec2 scrolled = scene().get<scene::UiScroll>(tracks).offset;
    shownTracks = std::move(wanted);
    clearRows();
    rows.clear();
    const ThemeColors& colors = themeColors();
    const float size = std::round(font * 1.1f);
    const float box = std::round(font * 1.15f);
    const float half = rowHeight() * 0.5f;
    for (std::size_t index = 0; index < animation.tracks.size(); ++index)
    {
        const AnimationTrack& track = animation.tracks[index];
        const bool found = index < editor.targets.size() && editor.targets[index].found;
        Row made;
        made.row = add(trackRows, "Track", wide(rowHeight()));
        // One line in two a little lighter, so that the eye follows a track across.
        scene().add<scene::UiImage>(made.row, scene::UiImage{.color = {1.0f, 1.0f, 1.0f, index % 2 == 1 ? 0.025f : 0.0f}});
        float x = font * 0.4f;
        made.enabled = add(made.row, "Enabled", UiRect{.anchorMin = {0.0f, 0.5f}, .anchorMax = {0.0f, 0.5f}, .offsetMin = {x, -box * 0.5f}, .offsetMax = {x + box, box * 0.5f}},
                           "toggle");
        scene().add<scene::UiImage>(made.enabled);
        scene().add<scene::UiToggle>(made.enabled);
        scene().add<scene::UiButton>(made.enabled);
        tooltip(made.enabled, "Whether the track plays");
        x += box + font * 0.5f;

        EntityIcon look{icons::Film, colors.animation};
        std::string what;
        switch (track.kind)
        {
        case AnimationTrackKind::Value:
            look = componentIcon(std::string_view(track.field).substr(0, track.field.find('.')));
            what = editorText(fieldLabel(track));
            break;
        case AnimationTrackKind::Event:
            look = {icons::Code, colors.gameCode};
            what = editorText("Events");
            break;
        case AnimationTrackKind::Audio:
            look = {icons::Volume, colors.audio};
            what = editorText("Sounds");
            break;
        case AnimationTrackKind::Clip:
            what = editorText("Clips");
            break;
        }
        const Entity picture = icon(kit, made.row, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 0.0f}, .offsetMin = {x, half - size * 0.5f}, .offsetMax = {x + size, half + size * 0.5f}},
                                    iconOf(look.icon), {});
        scene().get<scene::UiImage>(picture).color = linearColor(look.color);
        x += size + font * 0.4f;
        const float middleOf = x + (namesWidth() - x) * 0.45f;
        const std::size_t slash = track.target.rfind('/');
        const std::string called = !track.target.empty() ? track.target.substr(slash == std::string::npos ? 0 : slash + 1)
                                                         : std::string(edited.name(animation::rootOf(edited, edited.findEntity(editor.player))));
        const auto part = [&](float from, float to, const std::string& value, std::string_view style) {
            const Entity written = asWritten(text(made.row, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {0.0f, 1.0f}, .offsetMin = {from, 0.0f}, .offsetMax = {to - 4.0f, 0.0f},
                                                                   .clipChildren = true},
                                                  value, style));
            return written;
        };
        made.name = part(x, middleOf, called, "text");
        static_cast<void>(part(middleOf, namesWidth(), what, "dim"));
        const std::string where = track.target.empty() ? called : track.target;
        tooltip(made.row, found ? (track.kind == AnimationTrackKind::Value ? std::format("{}: {}", where, track.field) : where)
                                : editorFormat("There is no entity at {}", where));
        if (!found)
        {
            scene().get<scene::UiText>(made.name).color = linearColor(colors.error);
        }
        made.keys = add(made.row, "Keys", keysArea());
        scene().add<scene::UiPlot>(made.keys, scene::UiPlot{.kind = scene::UiPlotKind::Marks, .color = linearColor(colors.animation), .lineWidth = std::max(std::round(font * 0.36f), 3.0f)});
        rows.push_back(made);
    }
    scene().get<UiRect>(trackRows).offsetMax.y = rowHeight() * static_cast<float>(std::max<std::size_t>(rows.size(), 1));
    scene().get<scene::UiScroll>(tracks).offset = scrolled;
}

void AnimationPlayerUi::syncRows(const ToolsState& state, const LibraryAnimation& animation)
{
    const AnimationEditor& editor = state.animationEditor;
    const ThemeColors& colors = themeColors();
    const math::Vec4 tint = linearColor(colors.animation);
    const math::Vec4 chosen = linearColor(colors.text);
    for (std::size_t index = 0; index < rows.size(); ++index)
    {
        const AnimationTrack& track = animation.tracks[index];
        scene::UiPlot& plot = scene().get<scene::UiPlot>(rows[index].keys);
        plot.minValue = begin;
        plot.maxValue = end;
        plot.values.clear();
        plot.colors.clear();
        for (std::size_t key = 0; key < track.keys.size(); ++key)
        {
            plot.values.push_back(track.keys[key].time);
            math::Vec4 color = std::ranges::find(editor.keys, KeyRef{index, key}) != editor.keys.end() ? chosen : tint;
            color.w *= track.enabled ? 1.0f : 0.35f;
            plot.colors.push_back(color);
        }
        scene().get<scene::UiToggle>(rows[index].enabled).value = track.enabled;
    }
    show(hint, rows.empty());
    UiRect& past = scene().get<UiRect>(beyond);
    past.visible = animation.length < end;
    past.offsetMin = {std::max(xOf(animation.length), namesWidth()), 0.0f};
}

void AnimationPlayerUi::syncBar(const ToolsState& state, EditorUiKit& kit, const scene::Scene& edited, Entity entity, const LibraryAnimation* animation, bool live)
{
    const AnimationEditor& editor = state.animationEditor;
    const ThemeColors& colors = themeColors();
    ui::UiWorld& world = panel.world();
    fitText(kit, name, std::string(edited.name(entity)), true);
    scene().get<scene::UiImage>(pin.icon).color = linearColor(editor.pinned ? colors.accent : colors.textDim);
    show(clips.entity, edited.has<scene::Animator>(entity));
    const bool editable = editor.active;
    const bool any = animation != nullptr;
    show(animationBox, !renaming);
    show(renameBox, renaming);
    if (world.listedDropdown() != animationList)
    {
        std::vector<std::string> names;
        std::int32_t selected = -1;
        for (const LibraryAnimation& one : editor.data.animations)
        {
            if (one.name == editor.animation)
            {
                selected = static_cast<std::int32_t>(names.size());
            }
            names.push_back(one.name);
        }
        setChoice(animationList, std::move(names), selected);
    }
    show(more.entity, !live && !editor.file.empty());
    for (const Entity control : {play.entity, stop.entity, timeField})
    {
        show(control, any);
    }
    show(record.entity, any && !live);
    for (const Entity control : {lengthLabel, lengthField, stepLabel, stepField, loopBox})
    {
        show(control, any && editable);
    }
    const bool playing = live ? edited.get<AnimationPlayer>(entity).playing : editor.playing;
    if (shownPlaying != playing)
    {
        shownPlaying = playing;
        tooltip(play.entity, playing ? "Pause (Space)" : "Play (Space)");
        scene().get<scene::UiImage>(play.icon).texture = kit.icon(playing ? Icon::Pause : Icon::Play);
    }
    const math::Vec4 red = linearColor(colors.error);
    scene().get<scene::UiImage>(record.icon).color = editor.record ? red : linearColor(colors.textDim);
    // The head is red while it records, and dim while the viewport shows the scene rather than the pose.
    scene().get<scene::UiImage>(playhead).color = editor.record ? red : linearColor(editor.previewing || live ? colors.accent : colors.textDim);
    setNumber(timeField, editor.time);
    if (any)
    {
        setNumber(lengthField, animation->length);
        setNumber(stepField, animation->step);
        if (world.listedDropdown() != loopList)
        {
            scene().get<scene::UiDropdown>(loopList).selected = static_cast<std::int32_t>(animation->loop);
        }
    }
}

void AnimationPlayerUi::fillChoices(const ToolsState& state, const scene::Scene& edited, const AnimationTrack& track, const AnimationKey& key)
{
    const ui::UiWorld& world = panel.world();
    if (world.listedDropdown() == keyChoice)
    {
        return;
    }
    choiceAssets.clear();
    choiceNames.clear();
    std::vector<std::string> options;
    std::int32_t selected = -1;
    const reflection::FieldInfo* const field = track.kind == AnimationTrackKind::Value ? fieldOf(track) : nullptr;
    const std::size_t index = !state.animationEditor.keys.empty() ? state.animationEditor.keys.front().track : 0;
    const Entity target = index < state.animationEditor.targets.size() ? edited.findEntity(state.animationEditor.targets[index].entity) : Entity{};
    const AnimationPlayer* const other = track.kind == AnimationTrackKind::Clip && target.isValid() ? edited.tryGet<AnimationPlayer>(target) : nullptr;
    if (field != nullptr && !field->enumNames.empty())
    {
        for (const std::string_view value : field->enumNames)
        {
            if (value == key.text)
            {
                selected = static_cast<std::int32_t>(options.size());
            }
            choiceNames.emplace_back(value);
            options.emplace_back(editorText(displayName(value)));
        }
    }
    else if (other != nullptr)
    {
        // The animations of the other player, read from its file when the list may open.
        if (world.hovered() == keyChoice || world.focused() == keyChoice)
        {
            choiceNames = animationNames(state, other->library);
        }
        else if (!key.text.empty())
        {
            choiceNames = {key.text};
        }
        options = choiceNames;
        const auto found = std::ranges::find(choiceNames, key.text);
        selected = found != choiceNames.end() ? static_cast<std::int32_t>(std::distance(choiceNames.begin(), found)) : -1;
    }
    else
    {
        std::optional<asset::AssetType> type;
        if (track.kind == AnimationTrackKind::Audio)
        {
            type = asset::AssetType::AudioClip;
        }
        else if (track.kind == AnimationTrackKind::Clip)
        {
            type = asset::AssetType::AnimationClip;
        }
        else if (field != nullptr)
        {
            type = asset::parseAssetType(field->assetType);
        }
        const bool full = world.hovered() == keyChoice || world.focused() == keyChoice;
        if (full && state.database != nullptr)
        {
            for (const asset::AssetInfo& info : state.database->assets(type))
            {
                choiceAssets.push_back(info.id);
            }
        }
        else if (key.asset.isValid())
        {
            choiceAssets.push_back(key.asset);
        }
        for (const asset::AssetId id : choiceAssets)
        {
            if (id == key.asset)
            {
                selected = static_cast<std::int32_t>(options.size());
            }
            options.push_back(assetLabel(state, id));
        }
    }
    scene::UiDropdown& dropdown = scene().get<scene::UiDropdown>(keyChoice);
    dropdown.placeholder = other != nullptr ? (key.text.empty() ? editorText("Choose an animation") : key.text)
                           : key.asset.isValid() ? assetLabel(state, key.asset)
                                                 : editorText("Choose an asset");
    setChoice(keyChoice, std::move(options), selected);
}

void AnimationPlayerUi::syncKey(const ToolsState& state, const scene::Scene& edited, const LibraryAnimation& animation, bool editable)
{
    const AnimationEditor& editor = state.animationEditor;
    ui::UiWorld& world = panel.world();
    show(keyBar, editable);
    if (!editable)
    {
        return;
    }
    const Entity active = edited.findEntity(state.selection.active());
    scene::UiDropdown& list = scene().get<scene::UiDropdown>(propertyList);
    list.selected = -1;
    list.placeholder = active.isValid() ? editorText("Add a property…") : editorText("Select an entity");
    enable(addClips, active.isValid() && (edited.has<scene::Animator>(active) || (edited.has<AnimationPlayer>(active) && edited.uuid(active) != editor.player)));

    const bool some = !editor.keys.empty();
    const bool one = editor.keys.size() == 1;
    for (const Entity control : {keySeparator, removeKey.entity})
    {
        show(control, some);
    }
    show(keyTime, one);
    show(keyCount, editor.keys.size() > 1);
    const bool mixing = some && std::ranges::any_of(editor.keys, [&](const KeyRef& key) {
        const AnimationTrack& track = animation.tracks[key.track];
        return track.kind == AnimationTrackKind::Value && asset::mixes(track.value);
    });
    show(curveBox, mixing);
    for (const Entity control : {keyToggleBox, keyTextBox, keyChoiceBox, keySwatchBox, keyAmount})
    {
        show(control, false);
    }
    for (const Entity component : keyNumbers)
    {
        show(component, false);
    }
    if (!some)
    {
        return;
    }
    const KeyRef chosen = editor.keys.front();
    const AnimationTrack& track = animation.tracks[chosen.track];
    const AnimationKey& key = track.keys[chosen.key];
    if (world.listedDropdown() != curveList)
    {
        const std::vector<std::string> curves = curveNames();
        const auto found = std::ranges::find(curves, asset::curveName(key));
        scene().get<scene::UiDropdown>(curveList).selected = static_cast<std::int32_t>(std::distance(curves.begin(), found));
    }
    if (!one)
    {
        setText(keyCount, editorFormat("{} keys", editor.keys.size()));
        return;
    }
    setNumber(keyTime, key.time);
    const reflection::FieldInfo* const field = track.kind == AnimationTrackKind::Value ? fieldOf(track) : nullptr;
    if (track.kind == AnimationTrackKind::Event || (track.kind == AnimationTrackKind::Value && track.value == AnimationValueKind::Text &&
                                                    (field == nullptr || field->enumNames.empty())))
    {
        show(keyTextBox, true);
        setText(keyText, key.text);
        return;
    }
    if (track.kind == AnimationTrackKind::Audio || track.kind == AnimationTrackKind::Clip)
    {
        show(keyChoiceBox, true);
        fillChoices(state, edited, track, key);
        show(keyAmount, true);
        const bool clip = track.kind == AnimationTrackKind::Clip;
        scene::UiNumberField& amount = scene().get<scene::UiNumberField>(keyAmount);
        amount.minValue = clip ? -1.0f : 0.0f;
        amount.maxValue = clip ? 60.0f : 16.0f;
        // A clip whose fade is below zero takes that of its Animator.
        amount.format = clip ? (key.value.x < 0.0f ? editorText("own fade") : std::string("{} s")) : std::string("× {}");
        tooltip(keyAmount, clip ? "How long the clip takes to fade in; below zero, as its Animator does" : "How loud the sound is, times its own volume");
        setNumber(keyAmount, key.value.x);
        return;
    }
    switch (track.value)
    {
    case AnimationValueKind::Flag:
        show(keyToggleBox, true);
        setToggle(keyToggle, key.value.x != 0.0f);
        return;
    case AnimationValueKind::Text:
    case AnimationValueKind::Asset:
        show(keyChoiceBox, true);
        fillChoices(state, edited, track, key);
        return;
    default:
        break;
    }
    if (field != nullptr && field->color && track.components >= 3)
    {
        show(keySwatchBox, true);
        setSwatch(keySwatch, track.components == 4 ? key.value : math::Vec4(math::Vec3(key.value), 1.0f), track.components == 4);
        if (colorPopupOpen())
        {
            syncColorPopup(track.components == 4 ? key.value : math::Vec4(math::Vec3(key.value), 1.0f), track.components == 4);
        }
        return;
    }
    math::Vec4 shown = key.value;
    std::size_t count = track.components;
    std::string format = "{}";
    if (track.value == AnimationValueKind::Rotation)
    {
        shown = math::Vec4(shownAngles(math::Quat{key.value.w, key.value.x, key.value.y, key.value.z}), 0.0f);
        count = 3;
        format = "{}°";
    }
    else if (field != nullptr && field->angle)
    {
        shown = math::degrees(shown);
        format = "{}°";
    }
    for (std::size_t component = 0; component < count; ++component)
    {
        show(keyNumbers[component], true);
        scene::UiNumberField& box = scene().get<scene::UiNumberField>(keyNumbers[component]);
        box.format = format;
        box.dragSpeed = format == "{}" ? (track.value == AnimationValueKind::Integer ? 0.1f : 0.01f) : 0.5f;
        box.decimals = track.value == AnimationValueKind::Integer ? 0 : 3;
        box.step = track.value == AnimationValueKind::Integer ? 1.0f : 0.0f;
        setNumber(keyNumbers[component], shown[static_cast<int>(component)]);
    }
}

LibraryAnimation* AnimationPlayerUi::changeLive(ToolsState& state, std::string_view description)
{
    LibraryAnimation* const shown = state.animationEditor.current();
    if (shown == nullptr || !state.animationEditor.active)
    {
        return nullptr;
    }
    if (!before)
    {
        before = *shown;
        changing = description;
    }
    state.animationEditor.stale = true;
    return shown;
}

void AnimationPlayerUi::answerBar(ToolsState& state, scene::Scene& edited, Entity entity, bool live)
{
    AnimationEditor& editor = state.animationEditor;
    ui::UiWorld& world = panel.world();
    AnimationPlayer& player = edited.get<AnimationPlayer>(entity);
    if (world.wasClicked(pin.entity))
    {
        editor.pinned = !editor.pinned;
    }
    if (world.wasClicked(clips.entity))
    {
        editor.preferAnimator = true;
        editor.pinned = false;
    }
    if (world.wasChanged(animationList))
    {
        const std::int32_t chosen = scene().get<scene::UiDropdown>(animationList).selected;
        if (chosen >= 0 && static_cast<std::size_t>(chosen) < editor.data.animations.size())
        {
            editor.animation = editor.data.animations[static_cast<std::size_t>(chosen)].name;
            editor.time = 0.0f;
            editor.forward = true;
            editor.keys.clear();
            editor.stale = true;
            visibleBegin = 0.0f;
            visibleEnd = 0.0f;
            if (live)
            {
                animation::stop(player);
                animation::play(player, editor.animation);
            }
        }
    }
    if (world.wasClicked(more.entity))
    {
        const ui::LaidOutRect* const placed = world.canvases().empty() ? nullptr : world.canvases().front().layout.find(more.entity);
        enable(duplicateItem, editor.current() != nullptr);
        enable(renameItem, editor.current() != nullptr);
        enable(removeItem, editor.current() != nullptr);
        enable(autoplayItem, editor.current() != nullptr);
        show(autoplayItem.icon, !editor.animation.empty() && player.autoplay == editor.animation);
        world.openPopup(scene(), animationMenu, placed != nullptr ? std::optional(math::Vec2{placed->min.x, placed->max.y}) : std::nullopt);
    }
    if (world.wasClicked(newItem.entity))
    {
        addAnimation(state, "animation");
        renaming = true;
        renamingStarted = false;
    }
    if (world.wasClicked(duplicateItem.entity) && editor.current() != nullptr)
    {
        const LibraryAnimation copied = *editor.current();
        addAnimation(state, copied.name, &copied);
    }
    if (world.wasClicked(renameItem.entity))
    {
        renaming = true;
        renamingStarted = false;
    }
    if (world.wasClicked(removeItem.entity))
    {
        removeAnimation(state);
    }
    if (world.wasClicked(autoplayItem.entity) && editor.current() != nullptr)
    {
        const std::string chosen = player.autoplay == editor.animation ? std::string{} : editor.animation;
        state.pendingCommand = makeSetFieldCommand(edited.uuid(entity), "AnimationPlayer", "autoplay", serialization::TextValue(player.autoplay),
                                                   serialization::TextValue(chosen));
    }
    if (renaming)
    {
        // The field takes the keyboard as it appears, and gives its name once left; Escape keeps the former one.
        if (!renamingStarted)
        {
            renamingStarted = true;
            scene().get<scene::UiText>(renameField).text = editor.animation;
            world.startEditing(scene(), renameField, true);
        }
        else if (world.editedField() != renameField)
        {
            renaming = false;
            if (!panel.input().cancelPressed)
            {
                if (core::Result<void> renamed = renameAnimation(state, scene().get<scene::UiText>(renameField).text); !renamed)
                {
                    DEVEX_LOG_WARNING("{}", renamed.error());
                }
            }
        }
    }

    LibraryAnimation* const shown = editor.current();
    if (shown == nullptr)
    {
        return;
    }
    const auto togglePlay = [&] {
        if (live)
        {
            if (player.playing)
            {
                animation::pause(player);
            }
            else
            {
                animation::play(player, editor.animation);
            }
            return;
        }
        editor.playing = !editor.playing;
        editor.previewing = true;
        editor.forward = true;
        if (editor.playing && editor.time >= shown->length - 0.0005f && shown->loop == AnimationLoop::None)
        {
            editor.time = 0.0f;
        }
    };
    const bool keys = panel.focused() && !world.isEditing();
    if (world.wasClicked(play.entity) || (keys && state.input.pressed(platform::Key::Space, false)))
    {
        togglePlay();
    }
    if (world.wasClicked(stop.entity))
    {
        if (live)
        {
            animation::stop(player);
        }
        else
        {
            stopAnimationPreview(state, edited);
        }
        editor.time = 0.0f;
        editor.forward = true;
    }
    if (world.wasClicked(record.entity))
    {
        editor.record = !editor.record;
        editor.previewing |= editor.record;
    }
    if (world.wasChanged(timeField))
    {
        editor.time = std::clamp(scene().get<scene::UiNumberField>(timeField).value, 0.0f, std::max(shown->length, editor.time));
        editor.playing = false;
        editor.previewing = !live;
        if (live)
        {
            animation::pause(player);
            animation::seek(player, editor.time);
        }
    }
    if (!editor.active)
    {
        return;
    }
    if (world.wasChanged(lengthField))
    {
        if (LibraryAnimation* const changed = changeLive(state, "Change Length"))
        {
            changed->length = std::max(scene().get<scene::UiNumberField>(lengthField).value, 0.01f);
            editor.time = std::min(editor.time, changed->length);
        }
    }
    if (world.wasChanged(stepField))
    {
        if (LibraryAnimation* const changed = changeLive(state, "Change Snap"))
        {
            changed->step = std::max(scene().get<scene::UiNumberField>(stepField).value, 0.0f);
        }
    }
    if (world.wasChanged(loopList))
    {
        const std::int32_t chosen = scene().get<scene::UiDropdown>(loopList).selected;
        changeAnimation(state, "Change Loop", [&](LibraryAnimation& animation) { animation.loop = static_cast<AnimationLoop>(std::clamp(chosen, 0, 2)); });
    }

    // New tracks, about the entity selected.
    const Entity root = animation::rootOf(edited, entity);
    const Entity active = edited.findEntity(state.selection.active());
    if (world.wasChanged(propertyList) && active.isValid())
    {
        const std::int32_t chosen = scene().get<scene::UiDropdown>(propertyList).selected;
        if (chosen >= 0 && static_cast<std::size_t>(chosen) < properties.size() &&
            keyMarkOf(state, edited.uuid(active), properties[static_cast<std::size_t>(chosen)].path) != KeyMark::Keyed)
        {
            if (core::Result<void> keyed = toggleFieldKey(state, edited, active, properties[static_cast<std::size_t>(chosen)].path); !keyed)
            {
                DEVEX_LOG_WARNING("{}", keyed.error());
            }
        }
    }
    if (world.wasClicked(addTrack.entity))
    {
        const ui::LaidOutRect* const placed = world.canvases().empty() ? nullptr : world.canvases().front().layout.find(addTrack.entity);
        world.openPopup(scene(), kindMenu, placed != nullptr ? std::optional(math::Vec2{placed->min.x, placed->max.y}) : std::nullopt);
    }
    const auto addOf = [&](AnimationTrackKind kind, Entity about) {
        changeAnimation(state, "Add Track", [&](LibraryAnimation& animation) {
            animation.tracks.push_back({.kind = kind, .target = animation::targetPath(edited, root, about.isValid() ? about : root)});
        });
    };
    if (world.wasClicked(addEvents.entity))
    {
        addOf(AnimationTrackKind::Event, root);
    }
    if (world.wasClicked(addSounds.entity))
    {
        addOf(AnimationTrackKind::Audio, active);
    }
    if (world.wasClicked(addClips.entity) && active.isValid())
    {
        addOf(AnimationTrackKind::Clip, active);
    }
}

void AnimationPlayerUi::answerKey(ToolsState& state, const scene::Scene& edited)
{
    AnimationEditor& editor = state.animationEditor;
    ui::UiWorld& world = panel.world();
    if (editor.keys.empty() || editor.current() == nullptr)
    {
        return;
    }
    if (world.wasClicked(removeKey.entity))
    {
        changeAnimation(state, "Delete Keys", [&](LibraryAnimation& animation) { removeKeys(animation, editor.keys); });
        editor.keys.clear();
        return;
    }
    if (world.wasChanged(curveList))
    {
        const std::vector<std::string> curves = curveNames();
        const std::int32_t chosen = scene().get<scene::UiDropdown>(curveList).selected;
        if (chosen >= 0 && static_cast<std::size_t>(chosen) < curves.size())
        {
            changeAnimation(state, "Change Curve", [&](LibraryAnimation& animation) {
                for (const KeyRef& key : editor.keys)
                {
                    static_cast<void>(asset::setCurve(animation.tracks[key.track].keys[key.key], curves[static_cast<std::size_t>(chosen)]));
                }
            });
        }
    }
    if (editor.keys.size() != 1)
    {
        return;
    }
    if (world.wasChanged(keyTime))
    {
        const float wanted = std::max(scene().get<scene::UiNumberField>(keyTime).value, 0.0f);
        if (!before)
        {
            dragged = editor.keys;
        }
        if (LibraryAnimation* const changed = changeLive(state, "Move Keys"))
        {
            *changed = *before;
            const float from = changed->tracks[dragged.front().track].keys[dragged.front().key].time;
            editor.keys = moveKeys(*changed, dragged, wanted - from);
        }
        return;
    }
    const KeyRef chosen = editor.keys.front();
    const AnimationTrack& track = editor.current()->tracks[chosen.track];
    const auto change = [&](const auto& write) {
        if (LibraryAnimation* const changed = changeLive(state, "Change Key"))
        {
            write(changed->tracks[chosen.track].keys[chosen.key]);
            editor.previewing = true;
        }
    };
    const reflection::FieldInfo* const field = track.kind == AnimationTrackKind::Value ? fieldOf(track) : nullptr;
    for (std::size_t component = 0; component < keyNumbers.size(); ++component)
    {
        if (!world.wasChanged(keyNumbers[component]))
        {
            continue;
        }
        const float value = scene().get<scene::UiNumberField>(keyNumbers[component]).value;
        const auto at = static_cast<int>(component);
        change([&](AnimationKey& key) {
            if (track.value == AnimationValueKind::Rotation)
            {
                math::Vec3 degrees = shownAngles(math::Quat{key.value.w, key.value.x, key.value.y, key.value.z});
                degrees[at] = value;
                const math::Quat rotation = math::quatFromEulerAngles(math::radians(degrees));
                key.value = {rotation.x, rotation.y, rotation.z, rotation.w};
                return;
            }
            key.value[at] = field != nullptr && field->angle ? math::radians(value) : value;
        });
    }
    if (world.wasChanged(keyToggle))
    {
        change([&](AnimationKey& key) { key.value.x = scene().get<scene::UiToggle>(keyToggle).value ? 1.0f : 0.0f; });
    }
    if (world.wasChanged(keyAmount))
    {
        change([&](AnimationKey& key) { key.value.x = scene().get<scene::UiNumberField>(keyAmount).value; });
    }
    if (world.editedField() == keyText || world.wasSubmitted(keyText) || editingField == keyText)
    {
        if (const std::string& typed = scene().get<scene::UiText>(keyText).text; typed != track.keys[chosen.key].text && world.editedField() == keyText)
        {
            change([&](AnimationKey& key) { key.text = typed; });
        }
    }
    if (world.wasChanged(keyChoice))
    {
        const std::int32_t picked = scene().get<scene::UiDropdown>(keyChoice).selected;
        const auto index = static_cast<std::size_t>(std::max(picked, 0));
        change([&](AnimationKey& key) {
            if (index < choiceNames.size())
            {
                key.text = choiceNames[index];
                key.asset = {};
            }
            else if (index < choiceAssets.size())
            {
                key.asset = choiceAssets[index];
                key.text.clear();
            }
        });
    }
    if (world.wasClicked(keySwatch))
    {
        openColorPopup(keySwatch);
    }
    if (colorPopupOpen())
    {
        const math::Vec4 current = track.components == 4 ? track.keys[chosen.key].value : math::Vec4(math::Vec3(track.keys[chosen.key].value), 1.0f);
        if (const std::optional<math::Vec4> color = answerColorPopup(current))
        {
            change([&](AnimationKey& key) { key.value = track.components == 4 ? *color : math::Vec4(math::Vec3(*color), 0.0f); });
        }
    }
    static_cast<void>(edited);
}

std::optional<std::size_t> AnimationPlayerUi::rowAt(float y)
{
    const ui::UiWorld& world = panel.world();
    for (std::size_t index = 0; index < rows.size() && !world.canvases().empty(); ++index)
    {
        if (const ui::LaidOutRect* const row = world.canvases().front().layout.find(rows[index].row); row != nullptr && y >= row->min.y && y < row->max.y)
        {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> AnimationPlayerUi::keyNear(const AnimationTrack& track, float seconds) const
{
    std::optional<std::size_t> nearest;
    float closest = std::max(font * 0.55f, 5.0f) * (end - begin) / areaWidth;
    for (std::size_t index = 0; index < track.keys.size(); ++index)
    {
        if (const float away = std::abs(track.keys[index].time - seconds); away <= closest)
        {
            closest = away;
            nearest = index;
        }
    }
    return nearest;
}

void AnimationPlayerUi::addKeyAt(ToolsState& state, scene::Scene& edited, std::size_t track, float seconds)
{
    AnimationEditor& editor = state.animationEditor;
    const LibraryAnimation* const shown = editor.current();
    if (shown == nullptr || track >= shown->tracks.size())
    {
        return;
    }
    // What the track has there, or, for its first key, what the field has now.
    const AnimationTrack& about = shown->tracks[track];
    AnimationKey key;
    std::optional<animation::FieldState> now;
    if (const AnimationKey* const held = asset::keyAt(about, seconds))
    {
        key = *held;
        if (about.kind == AnimationTrackKind::Value && asset::mixes(about.value))
        {
            key.value = asset::sampleTrack(about, seconds, shown->length, shown->loop);
        }
    }
    else if (about.kind == AnimationTrackKind::Value)
    {
        const Entity entity = track < editor.targets.size() ? edited.findEntity(editor.targets[track].entity) : Entity{};
        if (core::Result<animation::FieldState> value = entity.isValid() ? animation::fieldState(edited, entity, about.field)
                                                                         : core::Result<animation::FieldState>(animation::FieldState{}))
        {
            now = std::move(*value);
        }
        if (!now || !now->value)
        {
            return;
        }
        key = *now->value;
    }
    else
    {
        key.text = about.kind == AnimationTrackKind::Event ? "event" : "";
        key.value.x = about.kind == AnimationTrackKind::Clip ? -1.0f : 1.0f;
    }
    key.time = seconds;
    changeAnimation(state, "Add Key", [&](LibraryAnimation& animation) {
        AnimationTrack& changed = animation.tracks[track];
        if (now)
        {
            changed.value = now->kind;
            changed.components = now->components;
        }
        editor.keys = {{track, insertKey(changed, key)}};
    });
}

void AnimationPlayerUi::answerTracks(ToolsState& state, scene::Scene& edited, Entity entity, float duration, bool live)
{
    AnimationEditor& editor = state.animationEditor;
    ui::UiWorld& world = panel.world();
    const ui::UiInput& input = panel.input();
    const Pointed over = answerTimeline(state, duration, false);
    const LibraryAnimation* const shown = editor.current();
    if (shown == nullptr)
    {
        return;
    }
    const auto snapped = [&](float seconds) {
        return state.input.ctrl() ? std::max(std::round(seconds * 1000.0f) / 1000.0f, 0.0f) : snapTime(*shown, seconds);
    };

    // On the ruler, the head follows the pointer.
    if (input.pointerPressed && over.ruler)
    {
        scrubbing = true;
    }
    scrubbing = scrubbing && input.pointerDown;
    if (scrubbing)
    {
        editor.time = std::min(snapped(over.seconds), shown->length);
        editor.playing = false;
        if (live)
        {
            AnimationPlayer& player = edited.get<AnimationPlayer>(entity);
            animation::pause(player);
            animation::seek(player, editor.time);
        }
        else
        {
            editor.previewing = true;
        }
    }
    // A double click on it shows the whole animation again.
    if (over.ruler && state.input.doubleClicked(Mouse::Left))
    {
        visibleBegin = 0.0f;
        visibleEnd = 0.0f;
    }
    if (!editor.active)
    {
        return;
    }

    for (std::size_t index = 0; index < rows.size() && index < shown->tracks.size(); ++index)
    {
        if (world.wasChanged(rows[index].enabled))
        {
            const bool enabled = scene().get<scene::UiToggle>(rows[index].enabled).value;
            changeAnimation(state, enabled ? "Enable Track" : "Disable Track", [&](LibraryAnimation& animation) { animation.tracks[index].enabled = enabled; });
            return;
        }
    }

    const std::optional<std::size_t> row = (over.inside && !over.ruler) || over.names ? rowAt(input.pointer.y) : std::nullopt;
    const std::optional<std::size_t> key = row && over.inside ? keyNear(shown->tracks[*row], over.seconds) : std::nullopt;
    if (state.input.clicked(Mouse::Right) && row)
    {
        menuTrack = row;
        menuTime = snapped(over.seconds);
        if (key && std::ranges::find(editor.keys, KeyRef{*row, *key}) == editor.keys.end())
        {
            editor.keys = {{*row, *key}};
        }
        show(addKeyItem.entity, over.inside);
        show(pasteItem.entity, over.inside && !editor.copied.empty());
        fitMenu(trackMenu, font * 13.0f);
        world.openPopup(scene(), trackMenu, input.pointer);
        return;
    }
    if (menuTrack && *menuTrack < shown->tracks.size())
    {
        if (world.wasClicked(addKeyItem.entity))
        {
            addKeyAt(state, edited, *menuTrack, menuTime);
            return;
        }
        if (world.wasClicked(pasteItem.entity))
        {
            changeAnimation(state, "Paste Keys", [&](LibraryAnimation& animation) { editor.keys = pasteKeys(animation, editor.copied, menuTime); });
            return;
        }
        if (world.wasClicked(removeTrackItem.entity))
        {
            editor.keys.clear();
            changeAnimation(state, "Delete Track", [&](LibraryAnimation& animation) {
                animation.tracks.erase(animation.tracks.begin() + static_cast<std::ptrdiff_t>(*menuTrack));
            });
            return;
        }
    }

    if (state.input.doubleClicked(Mouse::Left) && row && over.inside && !key)
    {
        addKeyAt(state, edited, *row, snapped(over.seconds));
        return;
    }
    if (input.pointerPressed && over.inside && !over.ruler)
    {
        if (key)
        {
            const KeyRef pressed{*row, *key};
            const auto there = std::ranges::find(editor.keys, pressed);
            if (state.input.ctrl() || state.input.shift())
            {
                if (there != editor.keys.end())
                {
                    editor.keys.erase(there);
                }
                else
                {
                    editor.keys.push_back(pressed);
                }
            }
            else if (there == editor.keys.end())
            {
                editor.keys = {pressed};
            }
            dragging = std::ranges::find(editor.keys, pressed) != editor.keys.end();
            moved = false;
            dragged = editor.keys;
            grabbedAt = over.seconds;
            grabbedTime = shown->tracks[*row].keys[*key].time;
        }
        else
        {
            if (!state.input.ctrl() && !state.input.shift())
            {
                editor.keys.clear();
            }
            choosingFrom = input.pointer;
        }
    }
    if (dragging && input.pointerDown && (moved || state.input.dragging(Mouse::Left, 3.0f)))
    {
        if (LibraryAnimation* const changed = changeLive(state, "Move Keys"))
        {
            moved = true;
            *changed = *before;
            editor.keys = moveKeys(*changed, dragged, snapped(grabbedTime + over.seconds - grabbedAt) - grabbedTime);
        }
    }
    if (!input.pointerDown)
    {
        dragging = false;
        if (choosingFrom)
        {
            // The keys of the rows the box goes over, between its two times.
            const math::Vec2 from = math::min(*choosingFrom, input.pointer);
            const math::Vec2 to = math::max(*choosingFrom, input.pointer);
            const ui::LaidOutRect* const area = world.canvases().empty() ? nullptr : world.canvases().front().layout.find(timeline);
            if (area != nullptr && to.x - from.x + to.y - from.y > 4.0f)
            {
                const auto timeAt = [&](float x) { return begin + (x - area->min.x - namesWidth()) / areaWidth * (end - begin); };
                for (std::size_t index = 0; index < rows.size(); ++index)
                {
                    const ui::LaidOutRect* const placed = world.canvases().front().layout.find(rows[index].row);
                    if (placed == nullptr || placed->max.y < from.y || placed->min.y > to.y)
                    {
                        continue;
                    }
                    for (std::size_t at = 0; at < shown->tracks[index].keys.size(); ++at)
                    {
                        const float when = shown->tracks[index].keys[at].time;
                        if (when >= timeAt(from.x) && when <= timeAt(to.x) && std::ranges::find(editor.keys, KeyRef{index, at}) == editor.keys.end())
                        {
                            editor.keys.push_back({index, at});
                        }
                    }
                }
                std::ranges::sort(editor.keys);
            }
            choosingFrom.reset();
        }
    }
    UiRect& box = scene().get<UiRect>(chooser);
    box.visible = false;
    if (choosingFrom)
    {
        if (const ui::LaidOutRect* const area = world.canvases().front().layout.find(timeline))
        {
            box.visible = true;
            box.offsetMin = math::min(*choosingFrom, input.pointer) - area->min;
            box.offsetMax = math::max(*choosingFrom, input.pointer) - area->min;
        }
    }
}

void AnimationPlayerUi::answerKeyboard(ToolsState& state)
{
    AnimationEditor& editor = state.animationEditor;
    const ui::UiWorld& world = panel.world();
    LibraryAnimation* const shown = editor.current();
    if (!panel.focused() || world.isEditing() || shown == nullptr || !editor.active || dragging)
    {
        return;
    }
    if (!editor.keys.empty() && state.input.pressed(platform::Key::Delete, false))
    {
        changeAnimation(state, "Delete Keys", [&](LibraryAnimation& animation) { removeKeys(animation, editor.keys); });
        editor.keys.clear();
        return;
    }
    if (!editor.keys.empty() && state.input.chord({.ctrl = true}, 'c'))
    {
        editor.copied = copyKeys(*shown, editor.keys);
    }
    if (!editor.copied.empty() && state.input.chord({.ctrl = true}, 'v'))
    {
        changeAnimation(state, "Paste Keys", [&](LibraryAnimation& animation) { editor.keys = pasteKeys(animation, editor.copied, editor.time); });
        return;
    }
    if (state.input.chord({.ctrl = true}, 'a'))
    {
        editor.keys.clear();
        for (std::size_t track = 0; track < shown->tracks.size(); ++track)
        {
            for (std::size_t key = 0; key < shown->tracks[track].keys.size(); ++key)
            {
                editor.keys.push_back({track, key});
            }
        }
    }
    // A step of the snap at a time.
    const float step = shown->step > 0.0f ? shown->step : 0.01f;
    for (const auto& [key, by] : {std::pair{platform::Key::Left, -step}, std::pair{platform::Key::Right, step}})
    {
        if (state.input.pressed(key))
        {
            editor.time = std::clamp(snapTime(*shown, editor.time + by), 0.0f, shown->length);
            editor.playing = false;
            editor.previewing = true;
        }
    }
}

void AnimationPlayerUi::update(ToolsState& state, EditorUiKit& kit, scene::Scene& edited, core::Duration delta)
{
    const ThemeColors& colors = themeColors();
    kit.refreshTheme(colors);
    if (!built || builtFont != state.theme.fontSize)
    {
        setFont(state.theme.fontSize);
        build(kit);
    }
    styleTooltips(colors);
    ui::UiWorld& world = panel.world();
    const float zoom = UiPanel::zoomFor(font);
    AnimationEditor& editor = state.animationEditor;
    const Entity entity = edited.findEntity(editor.player);
    const bool live = state.playState != PlayState::Editing;
    if (live)
    {
        // The panel follows the player of the game.
        const AnimationPlayer& player = edited.get<AnimationPlayer>(entity);
        if (!player.current.empty() && editor.data.find(player.current) != nullptr)
        {
            if (editor.animation != player.current)
            {
                editor.animation = player.current;
                editor.keys.clear();
                editor.stale = true;
            }
            editor.time = player.time;
        }
    }

    const LibraryAnimation* const shown = editor.current();
    syncBar(state, kit, edited, entity, shown, live);
    if (shown == nullptr)
    {
        if (!editor.error.empty())
        {
            say(editor.error, true, false);
        }
        else if (editor.file.empty())
        {
            say(editor.awaitedFile.empty() ? "The AnimationPlayer has no animations yet." : "Importing…", true, editor.awaitedFile.empty() && !live);
        }
        else
        {
            say("The file has no animation: add one with the menu above.", true, false);
        }
        panel.update(kit, delta, zoom);
        answerForm();
        answerBar(state, edited, entity, live);
        if (world.wasClicked(create.entity))
        {
            createAnimationLibrary(state, edited);
        }
        return;
    }
    show(message, false);
    show(createRow, false);
    show(timeline, true);
    show(bar, true);
    buildRows(kit, state, edited, *shown);
    // A little more than the animation, to drag its last keys past its end.
    float duration = shown->length;
    for (const AnimationTrack& track : shown->tracks)
    {
        duration = std::max(duration, track.keys.empty() ? 0.0f : track.keys.back().time);
    }
    // The view holds still under a drag.
    viewDuration = before && dragging ? viewDuration : duration * 1.1f;
    duration = viewDuration;
    layoutTimeline(state, duration, editor.time);
    syncRows(state, *shown);
    syncKey(state, edited, *shown, editor.active);
    {
        // The properties of the entity selected, made when the list may open.
        const Entity active = edited.findEntity(state.selection.active());
        if (editor.active && active.isValid() && world.listedDropdown() != propertyList && (world.hovered() == propertyList || world.focused() == propertyList))
        {
            properties = propertiesOf(edited, active);
            std::vector<std::string> options;
            for (const Property& property : properties)
            {
                options.push_back(property.label);
            }
            setChoice(propertyList, std::move(options), -1);
        }
    }

    panel.update(kit, delta, zoom);
    answerForm();
    answerBar(state, edited, entity, live);
    answerKey(state, edited);
    answerTracks(state, edited, entity, duration, live);
    answerKeyboard(state);

    // What was dragged or typed is one step, once nothing holds it.
    if (before && !world.held().isValid() && !world.editedField().isValid() && !colorPopupOpen() && !dragging)
    {
        LibraryAnimation former = std::move(*before);
        before.reset();
        dragged.clear();
        finishAnimationChange(state, changing, std::move(former));
    }
    if (!editor.active)
    {
        before.reset();
    }
}

void updateAnimationPlayerPanel(ToolsState& state, EditorUiKit& kit, scene::Scene& scene)
{
    if (!state.animationPlayerUi)
    {
        state.animationPlayerUi = std::make_shared<AnimationPlayerUi>();
    }
    state.animationPlayerUi->update(state, kit, scene, core::Duration(state.input.delta()));
}

void renderAnimationPlayerPanel(ToolsState& state, render::RenderWorld& world)
{
    if (state.animationPlayerUi && state.uiKit)
    {
        state.animationPlayerUi->panel.render(*state.uiKit, world, linearColor(themeColors().panel));
    }
}

} // namespace devex::tools::detail
