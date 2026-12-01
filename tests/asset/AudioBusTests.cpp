#include <devex/asset/AudioBus.hpp>
#include <devex/asset/Project.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using devex::asset::AudioBus;
using devex::asset::AudioEffect;
using devex::asset::AudioEffectKind;

TEST_CASE("A bus sends its sounds to a bus before it, or to Master", "[asset][audio]")
{
    const std::vector<AudioBus> buses{{.name = "Effects"}, {.name = "Music", .send = "Effects"}, {.name = "Voice", .send = "Ambience"},
                                      {.name = "Ambience", .send = "Music"}, {.name = "Loop", .send = "Loop"}};
    CHECK_FALSE(devex::asset::audioBusTarget(buses, 0).has_value());
    CHECK(devex::asset::audioBusTarget(buses, 1) == 0u);
    // A bus after it, or itself, would let the sounds go round: Master takes them.
    CHECK_FALSE(devex::asset::audioBusTarget(buses, 2).has_value());
    CHECK(devex::asset::audioBusTarget(buses, 3) == 1u);
    CHECK_FALSE(devex::asset::audioBusTarget(buses, 4).has_value());
    CHECK_FALSE(devex::asset::audioBusTarget(buses, 9).has_value());
}

TEST_CASE("A solo bus silences the others, unless its sounds go through them", "[asset][audio]")
{
    std::vector<AudioBus> buses{{.name = "Effects"}, {.name = "Music", .send = "Effects"}, {.name = "Voice"}};
    CHECK(devex::asset::audioBusAudible(buses, 2));
    buses[1].solo = true;
    CHECK(devex::asset::audioBusAudible(buses, 1));
    // Music goes to the speakers through Effects.
    CHECK(devex::asset::audioBusAudible(buses, 0));
    CHECK_FALSE(devex::asset::audioBusAudible(buses, 2));
    buses[1].mute = true;
    CHECK_FALSE(devex::asset::audioBusAudible(buses, 1));
}

TEST_CASE("Effects have the values of Godot's, kept within their bounds", "[asset][audio]")
{
    for (std::size_t index = 0; index < devex::asset::audioEffectKindCount; ++index)
    {
        const auto kind = static_cast<AudioEffectKind>(index);
        CAPTURE(devex::asset::audioEffectName(kind));
        CHECK(devex::asset::audioEffectFromName(devex::asset::audioEffectName(kind)) == kind);
        CHECK_FALSE(devex::asset::audioEffectLabel(kind).empty());
        CHECK(devex::asset::audioEffectParameters(kind).size() <= devex::asset::audioEffectValueCount);
        CHECK(devex::asset::audioEffectParameters(kind).size() >= 1);
    }
    AudioEffect reverb = devex::asset::makeAudioEffect(AudioEffectKind::Reverb);
    CHECK(reverb.enabled);
    CHECK(reverb.values[0] == 0.8f);
    CHECK(devex::asset::setAudioEffectValue(reverb, "wet", 3.0f));
    CHECK(reverb.values[5] == 1.0f);
    CHECK_FALSE(devex::asset::setAudioEffectValue(reverb, "cutoff_hz", 100.0f));
    CHECK_FALSE(devex::asset::audioEffectFromName("flanger").has_value());
}

TEST_CASE("Projects keep their buses and effects, and read the groups of older ones", "[asset][audio]")
{
    devex::asset::Project project;
    project.name = "Mixed";
    project.audio.buses[1].volume = 0.5f;
    project.audio.buses[1].send = "Effects";
    project.audio.buses[1].effects.push_back(devex::asset::makeAudioEffect(AudioEffectKind::Reverb));
    project.audio.buses[1].effects.back().values[1] = 0.25f;
    AudioEffect filter = devex::asset::makeAudioEffect(AudioEffectKind::LowPassFilter);
    filter.enabled = false;
    project.audio.buses[1].effects.push_back(filter);
    project.audio.buses[2].mute = true;
    project.audio.buses.push_back(AudioBus{.name = "Ambience", .solo = true, .bypassEffects = true});
    project.audio.masterEffects.push_back(devex::asset::makeAudioEffect(AudioEffectKind::Limiter));
    const std::string text = devex::asset::writeProjectText(project);
    CHECK(text.find("kind=\"reverb\"") != std::string::npos);
    const devex::core::Result<devex::asset::Project> read = devex::asset::parseProject(text, "mixed.dvxproj");
    REQUIRE(read.has_value());
    CHECK(read->audio == project.audio);

    // A project of an older Devex names its groups, which are the first buses.
    const devex::core::Result<devex::asset::Project> older = devex::asset::parseProject(
        "[project format=1 name=\"Old\"]\n[audio master_volume=0.5]\n[audio_group index=1 name=\"Soundtrack\" volume=0.25]\n"
        "[audio_group index=4 name=\"Footsteps\" volume=1]\n",
        "old.dvxproj");
    REQUIRE(older.has_value());
    REQUIRE(older->audio.buses.size() == 5);
    CHECK(older->audio.buses[0].name == "Effects");
    CHECK(older->audio.buses[1].name == "Soundtrack");
    CHECK(older->audio.buses[1].volume == 0.25f);
    CHECK(older->audio.buses[3].name.empty());
    CHECK(older->audio.buses[4].name == "Footsteps");
    CHECK(older->audio.masterVolume == 0.5f);
}
