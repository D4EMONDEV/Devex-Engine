#include <devex/asset/AnimationLibraryData.hpp>
#include <devex/asset/Artifact.hpp>
#include <devex/asset/import/AnimationLibraryFile.hpp>
#include <devex/asset/import/Importer.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using Catch::Approx;
using devex::asset::AnimationKey;
using devex::asset::AnimationLibraryData;
using devex::asset::AnimationLoop;
using devex::asset::AnimationTrack;
using devex::asset::AnimationTrackKind;
using devex::asset::AnimationValueKind;
using devex::asset::AssetId;
using devex::asset::KeyCurve;
using devex::asset::LibraryAnimation;
using devex::asset::sampleTrack;
using devex::math::Ease;
using devex::math::Vec4;

namespace {

[[nodiscard]] AnimationTrack numbers(std::initializer_list<AnimationKey> keys)
{
    return {.field = "Transform.position", .value = AnimationValueKind::Number, .components = 1, .keys = keys};
}

// One of everything a library holds.
[[nodiscard]] AnimationLibraryData everything()
{
    const AssetId asset = AssetId::generate();
    LibraryAnimation open{.name = "open", .length = 1.5f, .loop = AnimationLoop::PingPong, .step = 0.1f};
    open.tracks = {
        {.target = "Frame/Door#2", .field = "Transform.position", .components = 3,
         .keys = {{.time = 0.0f, .value = {1.0f, 2.0f, 3.0f, 0.0f}},
                  {.time = 0.5f, .value = {0.1f, -2.0f, 3.0f, 0.0f}, .ease = Ease::InOutSine},
                  {.time = 1.0f, .value = {0.0f, 0.0f, 0.0f, 0.0f}, .curve = KeyCurve::Smooth}}},
        {.target = "..", .field = "Transform.rotation", .value = AnimationValueKind::Rotation, .components = 4, .enabled = false,
         .keys = {{.time = 0.0f, .value = {0.0f, 0.0f, 0.0f, 1.0f}, .curve = KeyCurve::Step}}},
        {.field = "PointLight.intensity", .keys = {{.time = 0.25f, .value = {4.0f, 0.0f, 0.0f, 0.0f}}}},
        {.field = "SpriteRenderer.flip_x", .value = AnimationValueKind::Flag, .keys = {{.time = 0.0f, .value = {1.0f, 0.0f, 0.0f, 0.0f}}, {.time = 1.0f}}},
        {.field = "SpriteRenderer.order", .value = AnimationValueKind::Integer, .keys = {{.time = 0.0f, .value = {-3.0f, 0.0f, 0.0f, 0.0f}}}},
        {.field = "UiText.text", .value = AnimationValueKind::Text, .keys = {{.time = 0.0f, .text = "Say \"hello\"\nagain"}}},
        {.field = "SpriteRenderer.sprite", .value = AnimationValueKind::Asset, .keys = {{.time = 0.0f, .asset = asset}}},
        {.kind = AnimationTrackKind::Event, .keys = {{.time = 1.5f, .text = "opened"}}},
        {.kind = AnimationTrackKind::Audio, .target = "Frame",
         .keys = {{.time = 0.0f, .value = {1.0f, 0.0f, 0.0f, 0.0f}, .asset = asset}, {.time = 1.0f, .value = {0.25f, 0.0f, 0.0f, 0.0f}, .asset = asset}}},
        {.kind = AnimationTrackKind::Clip, .target = "Guard",
         .keys = {{.time = 0.0f, .value = {-1.0f, 0.0f, 0.0f, 0.0f}, .asset = asset}, {.time = 1.0f, .value = {0.25f, 0.0f, 0.0f, 0.0f}, .text = "wave"}}},
    };
    return {.animations = {open, {.name = "empty"}}};
}

} // namespace

TEST_CASE("An animation library reads back as it was written", "[asset][animations]")
{
    const AnimationLibraryData library = everything();
    const std::string text = devex::asset::writeAnimationLibraryFile(library);
    INFO(text);
    const auto parsed = devex::asset::parseAnimationLibraryFile(text);
    REQUIRE(parsed);
    CHECK(*parsed == library);
    CHECK(devex::asset::writeAnimationLibraryFile(*parsed) == text);

    const auto decoded = devex::asset::decodeAnimationLibrary(devex::asset::encodeAnimationLibrary(library));
    REQUIRE(decoded);
    CHECK(*decoded == library);
    REQUIRE(decoded->find("open") != nullptr);
    CHECK(decoded->find("close") == nullptr);

    std::vector<std::byte> cut = devex::asset::encodeAnimationLibrary(library);
    cut.resize(cut.size() / 2);
    CHECK_FALSE(devex::asset::decodeAnimationLibrary(cut));
}

TEST_CASE("The keys of an animation file come in any order, and its mistakes are told", "[asset][animations]")
{
    const auto parsed = devex::asset::parseAnimationLibraryFile(R"([animations format=1]

[animation name="slide"]

[track field="UiText.size"]
keys = list(key(1, 4, "out_back"), key(0, 2))
)");
    REQUIRE(parsed);
    const AnimationTrack& track = parsed->animations.front().tracks.front();
    REQUIRE(track.keys.size() == 2);
    CHECK(track.keys[0].value.x == 2.0f);
    CHECK(track.keys[1].ease == Ease::OutBack);

    const auto problem = [](std::string_view body) {
        const auto result = devex::asset::parseAnimationLibraryFile("[animations format=1]\n\n" + std::string(body));
        return result ? std::string{} : result.error().message;
    };
    CHECK(problem("[track field=\"A.b\"]\n").contains("after its animation"));
    CHECK(problem("[animation name=\"a\"]\n\n[animation name=\"a\"]\n").contains("twice"));
    CHECK(problem("[animation name=\"a\" length=0]\n").contains("length"));
    CHECK(problem("[animation name=\"a\" loop=\"round\"]\n").contains("ping_pong"));
    CHECK(problem("[animation name=\"a\"]\n\n[track field=\"position\"]\n").contains("Component.field"));
    CHECK(problem("[animation name=\"a\"]\n\n[track kind=\"smell\"]\n").contains("audio"));
    CHECK(problem("[animation name=\"a\"]\n\n[track field=\"A.b\"]\nkeys = list(key(0, 1), key(1, true))\n").contains("same kind"));
    CHECK(problem("[animation name=\"a\"]\n\n[track field=\"A.b\"]\nkeys = list(key(0, 1, \"wobbly\"))\n").contains("smooth"));
    CHECK(problem("[animation name=\"a\"]\n\n[track kind=\"audio\"]\nkeys = list(key(0, \"bell\"))\n").contains("sounds"));
    CHECK_FALSE(devex::asset::parseAnimationLibraryFile("[animations format=2]\n"));
    CHECK_FALSE(devex::asset::parseAnimationLibraryFile("[curve format=1]\n"));
}

TEST_CASE("A track holds its value before its first key and after its last one", "[asset][animations]")
{
    const AnimationTrack track = numbers({{.time = 1.0f, .value = Vec4{2.0f}}, {.time = 3.0f, .value = Vec4{6.0f}}});
    CHECK(sampleTrack(track, 0.0f, 4.0f, AnimationLoop::None).x == 2.0f);
    CHECK(sampleTrack(track, 1.0f, 4.0f, AnimationLoop::None).x == 2.0f);
    CHECK(sampleTrack(track, 2.0f, 4.0f, AnimationLoop::None).x == Approx(4.0f));
    CHECK(sampleTrack(track, 4.0f, 4.0f, AnimationLoop::None).x == 6.0f);
    CHECK(sampleTrack(numbers({}), 1.0f, 4.0f, AnimationLoop::None).x == 0.0f);
    CHECK(devex::asset::keyAt(numbers({}), 1.0f) == nullptr);
    CHECK(devex::asset::keyAt(track, 0.0f) == &track.keys[0]);
    CHECK(devex::asset::keyAt(track, 2.9f) == &track.keys[0]);
    CHECK(devex::asset::keyAt(track, 3.0f) == &track.keys[1]);
}

TEST_CASE("A track that loops goes on from its last key to its first", "[asset][animations]")
{
    const AnimationTrack track = numbers({{.time = 1.0f, .value = Vec4{0.0f}}, {.time = 3.0f, .value = Vec4{8.0f}}});
    // Two seconds from the key at 3 around the end at 4 to the key at 1.
    CHECK(sampleTrack(track, 4.0f, 4.0f, AnimationLoop::Loop).x == Approx(4.0f));
    CHECK(sampleTrack(track, 0.0f, 4.0f, AnimationLoop::Loop).x == Approx(4.0f));
    CHECK(sampleTrack(track, 0.5f, 4.0f, AnimationLoop::Loop).x == Approx(2.0f));
    CHECK(sampleTrack(track, 0.5f, 4.0f, AnimationLoop::PingPong).x == 0.0f);

    // A key past the end is never reached, and the loop does not go through it.
    AnimationTrack past = track;
    past.keys.push_back({.time = 9.0f, .value = Vec4{100.0f}});
    CHECK(sampleTrack(past, 4.0f, 4.0f, AnimationLoop::Loop).x == Approx(4.0f));

    // The same value at both ends: nothing jumps.
    const AnimationTrack closed = numbers({{.time = 0.0f, .value = Vec4{1.0f}}, {.time = 2.0f, .value = Vec4{3.0f}}, {.time = 4.0f, .value = Vec4{1.0f}}});
    CHECK(sampleTrack(closed, 3.999f, 4.0f, AnimationLoop::Loop).x == Approx(1.0f).margin(0.01));
    CHECK(sampleTrack(closed, 4.0f, 4.0f, AnimationLoop::Loop).x == Approx(1.0f));
}

TEST_CASE("The curve of a key says how its value goes on", "[asset][animations]")
{
    AnimationTrack track = numbers({{.time = 0.0f, .value = Vec4{0.0f}}, {.time = 1.0f, .value = Vec4{10.0f}}});
    track.keys[0].ease = Ease::InQuad;
    CHECK(sampleTrack(track, 0.5f, 1.0f, AnimationLoop::None).x == Approx(2.5f));
    track.keys[0].curve = KeyCurve::Step;
    CHECK(sampleTrack(track, 0.99f, 1.0f, AnimationLoop::None).x == 0.0f);
    CHECK(sampleTrack(track, 1.0f, 1.0f, AnimationLoop::None).x == 10.0f);

    // Smooth passes by every key, and goes straight where the keys do.
    AnimationTrack smooth = numbers({{.time = 0.0f, .value = Vec4{0.0f}}, {.time = 1.0f, .value = Vec4{1.0f}}, {.time = 2.0f, .value = Vec4{2.0f}},
                                     {.time = 3.0f, .value = Vec4{0.0f}}});
    for (AnimationKey& key : smooth.keys)
    {
        key.curve = KeyCurve::Smooth;
        CHECK(sampleTrack(smooth, key.time, 3.0f, AnimationLoop::None).x == Approx(key.value.x));
    }
    CHECK(sampleTrack(smooth, 0.5f, 3.0f, AnimationLoop::None).x == Approx(0.5f));
    // Without a corner at the key: the slope is the same on both sides.
    const auto at = [&smooth](float time) { return sampleTrack(smooth, time, 3.0f, AnimationLoop::None).x; };
    CHECK((at(2.0f) - at(1.99f)) / 0.01f == Approx((at(2.01f) - at(2.0f)) / 0.01f).margin(0.1));

    for (const std::string_view name : {"linear", "step", "smooth", "in_out_bounce"})
    {
        AnimationKey key;
        REQUIRE(devex::asset::setCurve(key, name));
        CHECK(devex::asset::curveName(key) == name);
    }
    AnimationKey key;
    CHECK_FALSE(devex::asset::setCurve(key, "wobbly"));
}

TEST_CASE("Rotations turn the short way round", "[asset][animations]")
{
    const auto turned = [](float degrees) {
        const devex::math::Quat rotation = devex::math::angleAxis(devex::math::radians(degrees), devex::math::Vec3{0.0f, 1.0f, 0.0f});
        return Vec4{rotation.x, rotation.y, rotation.z, rotation.w};
    };
    for (const KeyCurve curve : {KeyCurve::Eased, KeyCurve::Smooth})
    {
        // The opposite quaternion is the same rotation.
        const AnimationTrack track{.field = "Transform.rotation", .value = AnimationValueKind::Rotation, .components = 4,
                                   .keys = {{.time = 0.0f, .value = turned(0.0f), .curve = curve}, {.time = 1.0f, .value = -turned(90.0f), .curve = curve}}};
        const Vec4 half = sampleTrack(track, 0.5f, 1.0f, AnimationLoop::None);
        CHECK(devex::math::length(half) == Approx(1.0f));
        CHECK(std::abs(devex::math::dot(half, turned(45.0f))) == Approx(1.0f).margin(0.001));
    }
}

TEST_CASE("The files of animations are known to the importer", "[asset][animations]")
{
    const devex::asset::Importer* const importer = devex::asset::findImporterForExtension(devex::asset::animationLibraryExtension);
    REQUIRE(importer != nullptr);
    CHECK(importer->mainType == devex::asset::AssetType::AnimationLibrary);
}
