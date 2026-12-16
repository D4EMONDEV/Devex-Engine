// The Audio page of Project Settings: the mixer of the project as Godot's, Master and its effects, then each bus with its
// volume, its mute, solo and bypass, where it sends its sounds and its chain of effects.
#include "SettingsUi.hpp"

#include <devex/asset/AudioBus.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace devex::tools::detail
{

using scene::Entity;
using scene::UiRect;

namespace
{

constexpr std::size_t audioPage = 5;

// The list that adds an effect: what it says until one is chosen, then every kind.
[[nodiscard]] std::vector<std::string> effectChoices()
{
    std::vector<std::string> options{"Add Effect..."};
    for (std::size_t index = 0; index < asset::audioEffectKindCount; ++index)
    {
        options.emplace_back(asset::audioEffectLabel(static_cast<asset::AudioEffectKind>(index)));
    }
    return options;
}

} // namespace

void ProjectSettingsUi::buildAudio(EditorUiKit& kit)
{
    const float tool = closeButtonSize();
    const float volumeWidth = std::round(font * 6.0f);
    const ThemeColors& colors = themeColors();
    const auto buildEffects = [&](Section& card, BusCard& made, const std::vector<asset::AudioEffect>& effects) {
        made.effects.clear();
        for (std::size_t index = 0; index < effects.size(); ++index)
        {
            const asset::AudioEffect& effect = effects[index];
            EffectRow row;
            const FormRow header = formRow(card, std::format("{}. {}", index + 1, asset::audioEffectLabel(effect.kind)));
            row.enabled = toggle(header.editor);
            tooltip(row.enabled, "Off, the sounds go through the effect as they are");
            row.up = toolButton(kit, header.editor, Icon::ChevronUp, rightButton(tool, tool * 2.0f + gap * 2.0f));
            row.down = toolButton(kit, header.editor, Icon::ChevronDown, rightButton(tool, tool + gap));
            row.remove = toolButton(kit, header.editor, Icon::Trash, rightButton(tool, 0.0f));
            tooltip(row.up.entity, "Earlier in the chain");
            tooltip(row.down.entity, "Later in the chain");
            tooltip(row.remove.entity, "Remove the effect");
            enable(row.up, index > 0);
            enable(row.down, index + 1 < effects.size());
            for (const asset::AudioEffectParameter& parameter : asset::audioEffectParameters(effect.kind))
            {
                const FormRow value = formRow(card, std::string(parameter.label));
                row.values.push_back(numbers(value.editor, singleNumber,
                                             scene::UiNumberField{.minValue = parameter.minimum,
                                                                  .maxValue = parameter.maximum,
                                                                  .dragSpeed = (parameter.maximum - parameter.minimum) / 400.0f,
                                                                  .decimals = parameter.decimals})
                                         .front());
            }
            made.effects.push_back(std::move(row));
        }
        const FormRow add = formRow(card, "Add Effect");
        made.addEffect = choice(add.editor, effectChoices());
        tooltip(made.addEffect, "An effect at the end of the chain, which the sounds go through in order");
    };

    Section& master = pageCard(kit, audioPage, "Master");
    note(&master, "Every bus ends in Master, which goes to the speakers: its volume is Master Volume.", "dim", 2.0f);
    masterCard = BusCard{};
    buildEffects(master, masterCard, project.audio.masterEffects);

    busCards.clear();
    for (std::size_t index = 0; index < project.audio.buses.size(); ++index)
    {
        Section& card = pageCard(kit, audioPage, std::format("Bus {}", index));
        BusCard made;
        const FormRow name = formRow(card, "Name");
        made.name = field(name.editor, UiRect{.anchorMin = {0.0f, 0.0f}, .anchorMax = {1.0f, 1.0f}, .offsetMin = {0.0f, 0.0f},
                                               .offsetMax = {-volumeWidth - font * 0.4f, 0.0f}},
                          "", "unused");
        tooltip(made.name, "Code finds the bus by its name; AudioSource components keep its number");
        made.volume = numberBox(name.editor, "", colors.textDim, {.minValue = 0.0f, .maxValue = 2.0f, .dragSpeed = 0.005f, .decimals = 2});
        placeRight(scene(), made.volume, 0.0f, volumeWidth);
        tooltip(made.volume, "The volume of the bus, which code can change: 1 leaves the sounds as they are");
        const FormRow mute = formRow(card, "Mute");
        made.mute = toggle(mute.editor);
        tooltip(mute.row, "The bus is silent, and what sends to it");
        const FormRow solo = formRow(card, "Solo");
        made.solo = toggle(solo.editor);
        tooltip(solo.row, "Only the solo buses are heard, and those they send their sounds through");
        const FormRow bypass = formRow(card, "Bypass Effects");
        made.bypass = toggle(bypass.editor);
        tooltip(bypass.row, "The sounds go through without the effects");
        const FormRow send = formRow(card, "Send");
        made.send = asWritten(choice(send.editor));
        tooltip(send.row, "Where the sounds of the bus go on to: Master, or a bus before it");
        buildEffects(card, made, project.audio.buses[index].effects);
        if (index > 0)
        {
            made.remove = action(kit, actions(&card), Icon::Trash, "Remove Bus");
        }
        busCards.push_back(std::move(made));
    }

    Section& more = pageCard(kit, audioPage, "");
    note(&more, "AudioSource components and one-shot sounds play in a bus by its number; code finds a bus by its name and sets "
                "its volume, mutes it and turns its effects on and off.",
         "dim", 2.0f);
    addBus = action(kit, actions(&more), Icon::Plus, "Add Bus");
    note(&more, "Changes apply at once, and each time the game starts.");
}

void ProjectSettingsUi::syncAudio()
{
    const auto syncEffects = [&](BusCard& card, const std::vector<asset::AudioEffect>& effects) {
        for (std::size_t index = 0; index < card.effects.size() && index < effects.size(); ++index)
        {
            setToggle(card.effects[index].enabled, effects[index].enabled);
            for (std::size_t value = 0; value < card.effects[index].values.size() && value < effects[index].values.size(); ++value)
            {
                setNumber(card.effects[index].values[value], effects[index].values[value]);
            }
        }
        if (card.addEffect.isValid())
        {
            setChoice(card.addEffect, effectChoices(), 0);
        }
    };
    syncEffects(masterCard, project.audio.masterEffects);
    const std::vector<asset::AudioBus>& buses = project.audio.buses;
    for (std::size_t index = 0; index < busCards.size() && index < buses.size(); ++index)
    {
        const asset::AudioBus& bus = buses[index];
        BusCard& card = busCards[index];
        setText(card.name, bus.name);
        setNumber(card.volume, bus.volume);
        setToggle(card.mute, bus.mute);
        setToggle(card.solo, bus.solo);
        setToggle(card.bypass, bus.bypassEffects);
        card.sendNames = {"Master"};
        for (std::size_t other = 0; other < index; ++other)
        {
            if (!buses[other].name.empty())
            {
                card.sendNames.push_back(buses[other].name);
            }
        }
        const auto sent = std::ranges::find(card.sendNames, bus.send);
        const std::int32_t target = sent != card.sendNames.end() ? static_cast<std::int32_t>(sent - card.sendNames.begin()) : 0;
        setChoice(card.send, card.sendNames, target);
        syncEffects(card, bus.effects);
    }
    enable(addBus, buses.size() < asset::audioBusLimit);
}

void ProjectSettingsUi::answerAudio()
{
    const ui::UiWorld& world = panel.world();
    const auto toggled = [&](Entity entity) -> std::optional<bool> {
        return world.wasChanged(entity) ? std::optional(scene().get<scene::UiToggle>(entity).value) : std::nullopt;
    };
    const auto changedNumber = [&](Entity entity) -> std::optional<float> {
        return world.wasChanged(entity) ? std::optional(scene().get<scene::UiNumberField>(entity).value) : std::nullopt;
    };
    const auto chosen = [&](Entity entity) -> std::optional<std::size_t> {
        if (!entity.isValid() || !world.wasChanged(entity))
        {
            return std::nullopt;
        }
        const std::int32_t index = scene().get<scene::UiDropdown>(entity).selected;
        return index >= 0 ? std::optional(static_cast<std::size_t>(index)) : std::nullopt;
    };
    const auto clicked = [&](const PanelButton& button) { return button.entity.isValid() && world.wasClicked(button.entity); };

    const auto answerEffects = [&](BusCard& card, std::vector<asset::AudioEffect>& effects) {
        std::optional<std::size_t> raised;
        std::optional<std::size_t> removed;
        for (std::size_t index = 0; index < card.effects.size() && index < effects.size(); ++index)
        {
            const EffectRow& row = card.effects[index];
            if (const std::optional<bool> enabled = toggled(row.enabled))
            {
                effects[index].enabled = *enabled;
            }
            const std::span<const asset::AudioEffectParameter> parameters = asset::audioEffectParameters(effects[index].kind);
            for (std::size_t value = 0; value < row.values.size() && value < parameters.size(); ++value)
            {
                if (const std::optional<float> changed = changedNumber(row.values[value]))
                {
                    asset::setAudioEffectValue(effects[index], parameters[value].name, *changed);
                }
            }
            if (clicked(row.up) && index > 0)
            {
                raised = index;
            }
            else if (clicked(row.down) && index + 1 < effects.size())
            {
                raised = index + 1;
            }
            else if (clicked(row.remove))
            {
                removed = index;
            }
        }
        if (raised)
        {
            std::swap(effects[*raised], effects[*raised - 1]);
        }
        if (removed)
        {
            effects.erase(effects.begin() + static_cast<std::ptrdiff_t>(*removed));
        }
        if (const std::optional<std::size_t> kind = chosen(card.addEffect); kind && *kind > 0 && *kind <= asset::audioEffectKindCount)
        {
            effects.push_back(asset::makeAudioEffect(static_cast<asset::AudioEffectKind>(*kind - 1)));
        }
    };
    answerEffects(masterCard, project.audio.masterEffects);

    std::vector<asset::AudioBus>& buses = project.audio.buses;
    std::optional<std::size_t> removedBus;
    for (std::size_t index = 0; index < busCards.size() && index < buses.size(); ++index)
    {
        BusCard& card = busCards[index];
        asset::AudioBus& bus = buses[index];
        if (endedField.isValid() && endedField == card.name)
        {
            const std::string written = scene().get<scene::UiText>(card.name).text;
            // The buses that sent to it still do, by its new name; the first keeps one.
            if (written != bus.name && (index > 0 || !written.empty()))
            {
                for (asset::AudioBus& other : buses)
                {
                    if (!bus.name.empty() && other.send == bus.name)
                    {
                        other.send = written;
                    }
                }
                bus.name = written;
            }
        }
        if (const std::optional<float> volume = changedNumber(card.volume))
        {
            bus.volume = std::max(*volume, 0.0f);
        }
        if (const std::optional<bool> mute = toggled(card.mute))
        {
            bus.mute = *mute;
        }
        if (const std::optional<bool> solo = toggled(card.solo))
        {
            bus.solo = *solo;
        }
        if (const std::optional<bool> bypass = toggled(card.bypass))
        {
            bus.bypassEffects = *bypass;
        }
        if (const std::optional<std::size_t> send = chosen(card.send); send && *send < card.sendNames.size())
        {
            bus.send = *send == 0 ? std::string{} : card.sendNames[*send];
        }
        answerEffects(card, bus.effects);
        if (index > 0 && clicked(card.remove))
        {
            removedBus = index;
        }
    }
    if (removedBus)
    {
        // The sounds keep their bus by its number: a bus in the middle is left unused.
        buses[*removedBus] = asset::AudioBus{};
        while (buses.size() > 1 && buses.back() == asset::AudioBus{})
        {
            buses.pop_back();
        }
    }
    if (clicked(addBus) && buses.size() < asset::audioBusLimit)
    {
        std::string name = "Bus";
        for (int suffix = 2; std::ranges::any_of(buses, [&](const asset::AudioBus& bus) { return bus.name == name; }); ++suffix)
        {
            name = std::format("Bus {}", suffix);
        }
        buses.push_back(asset::AudioBus{.name = std::move(name)});
    }
}

} // namespace devex::tools::detail
