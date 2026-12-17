#include <devex/asset/import/TilesetFile.hpp>

#include <devex/serialization/Text.hpp>

#include <format>
#include <optional>

#include "AssetText.hpp"

namespace devex::asset {
namespace {

// 2: terrains. 3: custom collision outlines. 4: the shape of the cells, the size of the tiles, terrains that turn, offsets, prefabs
// and stamps.
constexpr std::int64_t tilesetFormat = 4;

[[nodiscard]] serialization::TextValue assetValue(AssetId id)
{
    return serialization::makeCall("asset", {serialization::TextValue(id.uuid.toString())});
}

[[nodiscard]] std::optional<math::Vec4> readColor(const serialization::TextValue& value)
{
    const serialization::TextCall* const call = serialization::asCall(value, "vec4");
    if (call == nullptr || call->arguments.size() != 4)
    {
        return std::nullopt;
    }
    math::Vec4 color{0.0f};
    for (int index = 0; index < 4; ++index)
    {
        const std::optional<double> number = serialization::asNumber(call->arguments[static_cast<std::size_t>(index)]);
        if (!number)
        {
            return std::nullopt;
        }
        color[index] = static_cast<float>(*number);
    }
    return color;
}

[[nodiscard]] std::optional<std::int32_t> readTerrain(const serialization::TextValue& value)
{
    const std::optional<std::int64_t> number = serialization::asInteger(value);
    if (!number || *number < noTerrain || *number >= static_cast<std::int64_t>(maxTerrains))
    {
        return std::nullopt;
    }
    return static_cast<std::int32_t>(*number);
}

[[nodiscard]] std::optional<math::Vec2> readPoint(const serialization::TextValue& value)
{
    const serialization::TextCall* const call = serialization::asCall(value, "vec2");
    if (call == nullptr || call->arguments.size() != 2)
    {
        return std::nullopt;
    }
    const std::optional<double> x = serialization::asNumber(call->arguments[0]);
    const std::optional<double> y = serialization::asNumber(call->arguments[1]);
    return x && y ? std::optional(math::Vec2{static_cast<float>(*x), static_cast<float>(*y)}) : std::nullopt;
}

// The shape of the cells and the size of the tiles, which the first line of the file holds.
[[nodiscard]] core::Result<void> readGrid(const serialization::TextSection& section, TilesetData& tileset)
{
    const auto read = [&section](std::string_view name, auto parse, auto& value) {
        const serialization::TextValue* const attribute = section.findAttribute(name);
        if (attribute == nullptr)
        {
            return true;
        }
        const std::string* const text = serialization::asString(*attribute);
        const auto parsed = text != nullptr ? parse(*text) : std::nullopt;
        value = parsed.value_or(value);
        return parsed.has_value();
    };
    if (!read("shape", parseTileShape, tileset.grid.shape))
    {
        return core::makeError(core::ErrorCode::Parse, "line {}: shape is \"square\", \"isometric\", \"half_offset\" or \"hexagon\"",
                               section.line);
    }
    if (!read("layout", parseTileLayout, tileset.grid.layout))
    {
        return core::makeError(core::ErrorCode::Parse, "line {}: layout is \"diamond\" or \"staggered\"", section.line);
    }
    if (!read("axis", parseTileAxis, tileset.grid.axis))
    {
        return core::makeError(core::ErrorCode::Parse, "line {}: axis is \"horizontal\" or \"vertical\"", section.line);
    }
    if (!read("fit", parseTileFit, tileset.fit))
    {
        return core::makeError(core::ErrorCode::Parse, "line {}: fit is \"cell\" or \"sprite\"", section.line);
    }
    return {};
}

// A stamp: its cells as x, y and value, one after the other.
[[nodiscard]] core::Result<TileStamp> readStamp(const serialization::TextSection& section)
{
    TileStamp stamp;
    if (const serialization::TextValue* const name = section.findAttribute("name"))
    {
        if (const std::string* const named = serialization::asString(*name))
        {
            stamp.name = *named;
        }
    }
    const serialization::TextValue* const cells = section.findProperty("cells");
    const serialization::TextCall* const list = cells != nullptr ? serialization::asCall(*cells, "list") : nullptr;
    if (list == nullptr || list->arguments.size() % 3 != 0 || list->arguments.size() / 3 > maxStampCells)
    {
        return core::makeError(core::ErrorCode::Parse, "line {}: the cells of a stamp are a list of x, y and tile, at most {} of them",
                               section.line, maxStampCells);
    }
    for (std::size_t index = 0; index < list->arguments.size(); index += 3)
    {
        const std::optional<std::int64_t> x = serialization::asInteger(list->arguments[index]);
        const std::optional<std::int64_t> y = serialization::asInteger(list->arguments[index + 1]);
        const std::optional<std::int64_t> value = serialization::asInteger(list->arguments[index + 2]);
        if (!x || !y || !value || *value < 0)
        {
            return core::makeError(core::ErrorCode::Parse, "line {}: the cells of a stamp are whole numbers", section.line);
        }
        stamp.cells.emplace_back(math::IVec2{static_cast<std::int32_t>(*x), static_cast<std::int32_t>(*y)}, static_cast<std::uint32_t>(*value));
    }
    return stamp;
}

// The terrains of a tile: its set, its middle and its sides and corners.
[[nodiscard]] core::Result<void> readTileTerrains(const serialization::TextSection& section, TileData& tile)
{
    if (const serialization::TextValue* const set = section.findAttribute("terrain_set"))
    {
        const std::optional<std::int64_t> number = serialization::asInteger(*set);
        if (!number || *number < noTerrain || *number >= static_cast<std::int64_t>(maxTerrainSets))
        {
            return core::makeError(core::ErrorCode::Parse, "line {}: terrain_set is the number of a terrain set", section.line);
        }
        tile.terrainSet = static_cast<std::int32_t>(*number);
    }
    if (const serialization::TextValue* const terrain = section.findAttribute("terrain"))
    {
        const std::optional<std::int32_t> read = readTerrain(*terrain);
        if (!read)
        {
            return core::makeError(core::ErrorCode::Parse, "line {}: terrain is the number of a terrain", section.line);
        }
        tile.terrain = *read;
    }
    if (const serialization::TextValue* const bits = section.findProperty("bits"))
    {
        const serialization::TextCall* const list = serialization::asCall(*bits, "list");
        if (list == nullptr || list->arguments.size() != tileNeighborCount)
        {
            return core::makeError(core::ErrorCode::Parse, "line {}: the bits are a list of {} terrains", section.line,
                                   tileNeighborCount);
        }
        for (std::size_t index = 0; index < tileNeighborCount; ++index)
        {
            const std::optional<std::int32_t> read = readTerrain(list->arguments[index]);
            if (!read)
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: a bit is the number of a terrain, or -1", section.line);
            }
            tile.terrainBits[index] = *read;
        }
    }
    if (const serialization::TextValue* const probability = section.findProperty("probability"))
    {
        tile.probability = static_cast<float>(serialization::asNumber(*probability).value_or(1.0));
    }
    return {};
}

} // namespace

core::Result<TilesetData> parseTilesetFile(std::string_view text)
{
    const core::Result<serialization::TextDocument> document = serialization::parseText(text);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    if (document->sections.empty() || document->sections.front().type != "tileset")
    {
        return core::makeError(core::ErrorCode::Parse, "a tileset file starts with [tileset]");
    }
    const serialization::TextValue* const format = document->sections.front().findAttribute("format");
    if (format == nullptr || serialization::asInteger(*format).value_or(tilesetFormat + 1) > tilesetFormat)
    {
        return core::makeError(core::ErrorCode::Unsupported, "the tileset needs a newer version of Devex");
    }
    TilesetData tileset;
    if (core::Result<void> grid = readGrid(document->sections.front(), tileset); !grid)
    {
        return std::unexpected(grid.error());
    }
    for (const serialization::TextSection& section : document->sections)
    {
        if (section.type == "stamp")
        {
            core::Result<TileStamp> stamp = readStamp(section);
            if (!stamp)
            {
                return std::unexpected(stamp.error());
            }
            tileset.stamps.push_back(std::move(*stamp));
            continue;
        }
        if (section.type == "terrain_set")
        {
            TerrainSetData& set = tileset.terrainSets.emplace_back();
            if (const serialization::TextValue* const mode = section.findAttribute("mode"))
            {
                const std::string* const name = serialization::asString(*mode);
                const std::optional<TerrainMode> parsed = name != nullptr ? parseTerrainMode(*name) : std::nullopt;
                if (!parsed)
                {
                    return core::makeError(core::ErrorCode::Parse,
                                           "line {}: mode is \"corners_and_sides\", \"corners\" or \"sides\"", section.line);
                }
                set.mode = *parsed;
            }
            const serialization::TextValue* const mirrorX = section.findAttribute("mirror_x");
            const serialization::TextValue* const mirrorY = section.findAttribute("mirror_y");
            set.mirrorX = mirrorX != nullptr && serialization::asBool(*mirrorX).value_or(false);
            set.mirrorY = mirrorY != nullptr && serialization::asBool(*mirrorY).value_or(false);
            const serialization::TextValue* const rotate = section.findAttribute("rotate");
            set.rotate = rotate != nullptr && serialization::asBool(*rotate).value_or(false);
            continue;
        }
        if (section.type == "terrain")
        {
            if (tileset.terrainSets.empty())
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: a terrain follows its [terrain_set]", section.line);
            }
            TerrainData& terrain = tileset.terrainSets.back().terrains.emplace_back();
            if (const serialization::TextValue* const name = section.findAttribute("name"))
            {
                if (const std::string* const named = serialization::asString(*name))
                {
                    terrain.name = *named;
                }
            }
            if (const serialization::TextValue* const color = section.findAttribute("color"))
            {
                const std::optional<math::Vec4> read = readColor(*color);
                if (!read)
                {
                    return core::makeError(core::ErrorCode::Parse, "line {}: the colour of a terrain is a vec4(...)", section.line);
                }
                terrain.color = *read;
            }
            continue;
        }
        if (section.type != "tile")
        {
            continue;
        }
        TileData tile;
        const serialization::TextValue* const id = section.findAttribute("id");
        const std::optional<std::int64_t> number = id != nullptr ? serialization::asInteger(*id) : std::nullopt;
        if (!number || *number <= 0)
        {
            return core::makeError(core::ErrorCode::Parse, "line {}: a tile needs an id", section.line);
        }
        tile.id = static_cast<std::uint32_t>(*number);
        if (const serialization::TextValue* const sprite = section.findAttribute("sprite"))
        {
            const std::optional<AssetId> asset = readAsset(*sprite);
            if (!asset)
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: the sprite is an asset(\"uuid\")", section.line);
            }
            tile.sprite = *asset;
        }
        if (const serialization::TextValue* const collision = section.findAttribute("collision"))
        {
            const std::string* const name = serialization::asString(*collision);
            const std::optional<TileCollision> parsed = name != nullptr ? parseTileCollision(*name) : std::nullopt;
            if (!parsed)
            {
                return core::makeError(
                    core::ErrorCode::Parse,
                    "line {}: collision is \"none\", \"full\", \"top\" or \"polygon\"",
                    section.line);
            }
            tile.collision = *parsed;
        }
        if (const auto* points = section.findProperty("collision_points"))
        {
            const auto* list = serialization::asCall(*points, "list");
            if (list == nullptr || list->arguments.size() > maxTileCollisionPoints)
                return core::makeError(
                    core::ErrorCode::Parse,
                    "line {}: collision_points is a list of at most {} vec2 points", section.line,
                    maxTileCollisionPoints);
            for (const auto& point : list->arguments)
            {
                const auto* vector = serialization::asCall(point, "vec2");
                if (vector == nullptr || vector->arguments.size() != 2)
                    return core::makeError(core::ErrorCode::Parse,
                                           "line {}: a collision point is a vec2(x, y)",
                                           section.line);
                const auto x = serialization::asNumber(vector->arguments[0]),
                           y = serialization::asNumber(vector->arguments[1]);
                if (!x || !y)
                    return core::makeError(core::ErrorCode::Parse,
                                           "line {}: collision coordinates are numbers",
                                           section.line);
                tile.collisionPoints.emplace_back(static_cast<float>(*x), static_cast<float>(*y));
            }
        }
        if (const auto* oneWay = section.findAttribute("collision_one_way"))
        {
            const auto parsed = serialization::asBool(*oneWay);
            if (!parsed)
                return core::makeError(core::ErrorCode::Parse,
                                       "line {}: collision_one_way is a boolean", section.line);
            tile.collisionOneWay = *parsed;
        }
        if (const serialization::TextValue* const frames = section.findProperty("frames"))
        {
            const serialization::TextCall* const list = serialization::asCall(*frames, "list");
            if (list == nullptr)
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: the frames are a list(...)", section.line);
            }
            for (const serialization::TextValue& frame : list->arguments)
            {
                const std::optional<AssetId> asset = readAsset(frame);
                if (!asset)
                {
                    return core::makeError(core::ErrorCode::Parse, "line {}: a frame is an asset(\"uuid\")", section.line);
                }
                tile.frames.push_back(*asset);
            }
        }
        if (const serialization::TextValue* const fps = section.findProperty("fps"))
        {
            tile.fps = static_cast<float>(serialization::asNumber(*fps).value_or(0.0));
        }
        if (const serialization::TextValue* const data = section.findProperty("data"))
        {
            if (const std::string* const value = serialization::asString(*data))
            {
                tile.data = *value;
            }
        }
        if (const serialization::TextValue* const occluder = section.findAttribute("occluder"))
        {
            tile.occluder = serialization::asBool(*occluder).value_or(false);
        }
        if (const serialization::TextValue* const prefab = section.findAttribute("prefab"))
        {
            const std::optional<AssetId> asset = readAsset(*prefab);
            if (!asset)
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: the prefab is an asset(\"uuid\")", section.line);
            }
            tile.prefab = *asset;
        }
        if (const serialization::TextValue* const offset = section.findProperty("offset"))
        {
            const std::optional<math::Vec2> read = readPoint(*offset);
            if (!read)
            {
                return core::makeError(core::ErrorCode::Parse, "line {}: the offset of a tile is a vec2(x, y)", section.line);
            }
            tile.offset = *read;
        }
        if (const serialization::TextValue* const origin = section.findProperty("y_sort_origin"))
        {
            tile.ySortOrigin = static_cast<float>(serialization::asNumber(*origin).value_or(0.0));
        }
        if (core::Result<void> terrains = readTileTerrains(section, tile); !terrains)
        {
            return std::unexpected(terrains.error());
        }
        tileset.tiles.push_back(std::move(tile));
    }
    for (TileData& tile : tileset.tiles)
    {
        if (tileset.terrainSet(tile.terrainSet) != nullptr)
        {
            normalizeTerrains(tile, tileset);
        }
    }
    if (core::Result<void> valid = validate(tileset); !valid)
    {
        return std::unexpected(valid.error());
    }
    return tileset;
}

std::string writeTilesetFile(const TilesetData& tileset)
{
    serialization::TextDocument document;
    serialization::TextSection& header = document.sections.emplace_back();
    header.type = "tileset";
    header.attributes.push_back({"format", serialization::TextValue(tilesetFormat)});
    // The shape of the cells when they are not squares, and only what it reads.
    if (tileset.grid.shape != TileShape::Square)
    {
        header.attributes.push_back({"shape", serialization::TextValue(std::string(toString(tileset.grid.shape)))});
        if (tileset.grid.shape == TileShape::Isometric)
        {
            header.attributes.push_back({"layout", serialization::TextValue(std::string(toString(tileset.grid.layout)))});
        }
        else
        {
            header.attributes.push_back({"axis", serialization::TextValue(std::string(toString(tileset.grid.axis)))});
        }
    }
    if (tileset.fit != TileFit::Cell)
    {
        header.attributes.push_back({"fit", serialization::TextValue(std::string(toString(tileset.fit)))});
    }
    for (const TerrainSetData& set : tileset.terrainSets)
    {
        serialization::TextSection& setSection = document.sections.emplace_back();
        setSection.type = "terrain_set";
        setSection.attributes.push_back({"mode", serialization::TextValue(std::string(toString(set.mode)))});
        setSection.attributes.push_back({"mirror_x", serialization::TextValue(set.mirrorX)});
        setSection.attributes.push_back({"mirror_y", serialization::TextValue(set.mirrorY)});
        if (set.rotate)
        {
            setSection.attributes.push_back({"rotate", serialization::TextValue(true)});
        }
        for (const TerrainData& terrain : set.terrains)
        {
            serialization::TextSection& terrainSection = document.sections.emplace_back();
            terrainSection.type = "terrain";
            terrainSection.attributes.push_back({"name", serialization::TextValue(terrain.name)});
            terrainSection.attributes.push_back(
                {"color", serialization::makeCall("vec4", {serialization::shortestNumber(terrain.color.x), serialization::shortestNumber(terrain.color.y), serialization::shortestNumber(terrain.color.z),
                                                           serialization::shortestNumber(terrain.color.w)})});
        }
    }
    for (const TileData& tile : tileset.tiles)
    {
        serialization::TextSection& section = document.sections.emplace_back();
        section.type = "tile";
        section.attributes.push_back({"id", serialization::TextValue(static_cast<std::int64_t>(tile.id))});
        section.attributes.push_back({"sprite", assetValue(tile.sprite)});
        section.attributes.push_back({"collision", serialization::TextValue(std::string(toString(tile.collision)))});
        if (tile.collisionOneWay)
            section.attributes.push_back({"collision_one_way", serialization::TextValue(true)});
        if (!tile.collisionPoints.empty())
        {
            std::vector<serialization::TextValue> points;
            for (const auto point : tile.collisionPoints)
                points.push_back(
                    serialization::makeCall("vec2", {serialization::shortestNumber(point.x), serialization::shortestNumber(point.y)}));
            section.properties.push_back(
                {"collision_points", serialization::makeCall("list", std::move(points))});
        }
        if (tile.occluder)
        {
            section.attributes.push_back({"occluder", serialization::TextValue(true)});
        }
        if (tile.prefab.isValid())
        {
            section.attributes.push_back({"prefab", assetValue(tile.prefab)});
        }
        if (tile.offset != math::Vec2{0.0f})
        {
            section.properties.push_back(
                {"offset", serialization::makeCall("vec2", {serialization::shortestNumber(tile.offset.x), serialization::shortestNumber(tile.offset.y)})});
        }
        if (tile.ySortOrigin != 0.0f)
        {
            section.properties.push_back({"y_sort_origin", serialization::shortestNumber(tile.ySortOrigin)});
        }
        if (tile.terrainSet != noTerrain)
        {
            section.attributes.push_back({"terrain_set", serialization::TextValue(static_cast<std::int64_t>(tile.terrainSet))});
            section.attributes.push_back({"terrain", serialization::TextValue(static_cast<std::int64_t>(tile.terrain))});
        }
        if (!tile.frames.empty())
        {
            std::vector<serialization::TextValue> frames;
            for (const AssetId frame : tile.frames)
            {
                frames.push_back(assetValue(frame));
            }
            section.properties.push_back({"frames", serialization::makeCall("list", std::move(frames))});
            section.properties.push_back({"fps", serialization::shortestNumber(tile.fps)});
        }
        if (!tile.data.empty())
        {
            section.properties.push_back({"data", serialization::TextValue(tile.data)});
        }
        if (tile.terrainSet != noTerrain && tile.terrainBits != noTerrainBits)
        {
            std::vector<serialization::TextValue> bits;
            for (const std::int32_t bit : tile.terrainBits)
            {
                bits.emplace_back(static_cast<std::int64_t>(bit));
            }
            section.properties.push_back({"bits", serialization::makeCall("list", std::move(bits))});
        }
        if (tile.probability != 1.0f)
        {
            section.properties.push_back({"probability", serialization::shortestNumber(tile.probability)});
        }
    }
    for (const TileStamp& stamp : tileset.stamps)
    {
        serialization::TextSection& section = document.sections.emplace_back();
        section.type = "stamp";
        section.attributes.push_back({"name", serialization::TextValue(stamp.name)});
        std::vector<serialization::TextValue> cells;
        cells.reserve(stamp.cells.size() * 3);
        for (const auto& [cell, value] : stamp.cells)
        {
            cells.emplace_back(static_cast<std::int64_t>(cell.x));
            cells.emplace_back(static_cast<std::int64_t>(cell.y));
            cells.emplace_back(static_cast<std::int64_t>(value));
        }
        section.properties.push_back({"cells", serialization::makeCall("list", std::move(cells))});
    }
    return serialization::writeText(document);
}

} // namespace devex::asset
