#include <devex/scene/TilemapComponents.hpp>

#include <devex/core/Base64.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <optional>
#include <utility>

namespace devex::scene {
namespace {

constexpr std::int32_t blockSize = TileGrid::blockSize;
constexpr std::size_t cellCount = static_cast<std::size_t>(blockSize * blockSize);

[[nodiscard]] constexpr std::int32_t floorDivide(std::int32_t value, std::int32_t divisor) noexcept
{
    return value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor);
}

// The block holding a cell, and the index of the cell in it, row by row from the bottom.
[[nodiscard]] std::pair<std::pair<std::int32_t, std::int32_t>, std::size_t> locate(math::IVec2 cell) noexcept
{
    const std::int32_t blockX = floorDivide(cell.x, blockSize);
    const std::int32_t blockY = floorDivide(cell.y, blockSize);
    const auto index = static_cast<std::size_t>((cell.y - blockY * blockSize) * blockSize + (cell.x - blockX * blockSize));
    return {{blockX, blockY}, index};
}

[[nodiscard]] std::optional<std::int32_t> parseInteger(std::string_view text)
{
    std::int32_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc{} && end == text.data() + text.size() ? std::optional(value) : std::nullopt;
}

// "x,y:cells", or "x,y,32:cells" when they take four bytes: the coordinates of the block and its cells, or nothing when the text is
// not one.
[[nodiscard]] std::optional<std::pair<std::pair<std::int32_t, std::int32_t>, std::array<std::uint32_t, cellCount>>>
decodeBlock(std::string_view text)
{
    const std::size_t colon = text.find(':');
    const std::size_t comma = text.find(',');
    if (colon == std::string_view::npos || comma == std::string_view::npos || comma > colon)
    {
        return std::nullopt;
    }
    const std::size_t second = text.substr(0, colon).find(',', comma + 1);
    const bool wide = second != std::string_view::npos;
    const std::optional<std::int32_t> x = parseInteger(text.substr(0, comma));
    const std::optional<std::int32_t> y = parseInteger(text.substr(comma + 1, (wide ? second : colon) - comma - 1));
    const std::optional<std::vector<std::byte>> bytes = core::decodeBase64(text.substr(colon + 1));
    const std::size_t width = wide ? 4 : 2;
    if (!x || !y || !bytes || bytes->size() != cellCount * width || (wide && text.substr(second + 1, colon - second - 1) != "32"))
    {
        return std::nullopt;
    }
    std::array<std::uint32_t, cellCount> cells{};
    for (std::size_t index = 0; index < cellCount; ++index)
    {
        for (std::size_t byte = 0; byte < width; ++byte)
        {
            cells[index] |= std::to_integer<std::uint32_t>((*bytes)[index * width + byte]) << (byte * 8);
        }
    }
    return std::pair{std::pair{*x, *y}, cells};
}

[[nodiscard]] std::string encodeBlock(std::pair<std::int32_t, std::int32_t> key, const std::array<std::uint32_t, cellCount>& cells)
{
    // Two bytes hold a cell that is not swapped across its diagonal, as they always did.
    const bool wide = std::ranges::any_of(cells, [](std::uint32_t cell) { return cell > 0xFFFF; });
    const std::size_t width = wide ? 4 : 2;
    std::vector<std::byte> bytes(cellCount * width);
    for (std::size_t index = 0; index < cellCount; ++index)
    {
        for (std::size_t byte = 0; byte < width; ++byte)
        {
            bytes[index * width + byte] = static_cast<std::byte>((cells[index] >> (byte * 8)) & 0xFF);
        }
    }
    return std::format("{},{}{}:{}", key.first, key.second, wide ? ",32" : "", core::encodeBase64(bytes));
}

// Adds the painted cells of a block.
void addCells(std::vector<TileCell>& cells, std::pair<std::int32_t, std::int32_t> key, const std::array<std::uint32_t, cellCount>& block)
{
    for (std::size_t index = 0; index < cellCount; ++index)
    {
        if (block[index] != 0)
        {
            const auto local = static_cast<std::int32_t>(index);
            cells.push_back({.cell = {key.first * blockSize + local % blockSize, key.second * blockSize + local / blockSize}, .value = block[index]});
        }
    }
}

// Whether the text is the block of these coordinates, whatever the width of its cells.
[[nodiscard]] bool isBlock(std::string_view text, std::string_view coordinates) noexcept
{
    return text.size() > coordinates.size() && text.starts_with(coordinates) &&
           (text[coordinates.size()] == ':' || text[coordinates.size()] == ',');
}

[[nodiscard]] bool isEmpty(const std::array<std::uint32_t, cellCount>& cells) noexcept
{
    return std::ranges::all_of(cells, [](std::uint32_t cell) { return cell == 0; });
}

// The world transform with the cells scaled in: cell coordinates to the world.
[[nodiscard]] math::Mat4 cellsToWorld(const Tilemap& tilemap, const math::Mat4& world) noexcept
{
    return world * math::scale(math::Mat4{1.0f}, math::Vec3{tilemap.cellSize.x, tilemap.cellSize.y, 1.0f});
}

} // namespace

DEVEX_REFLECT(Tilemap)
{
    type.field("tileset", &Tilemap::tileset, {.assetType = "tileset", .group = "Tiles"})
        .field("cell_size", &Tilemap::cellSize)
        .field("color", &Tilemap::color, {.color = true, .group = "Rendering"})
        .field("sorting_layer", &Tilemap::sortingLayer, {.sortingLayer = true})
        .field("order", &Tilemap::order)
        .field("y_sort", &Tilemap::ySort)
        .field("y_sort_origin", &Tilemap::ySortOrigin)
        .field("blend", &Tilemap::blend)
        .field("lit", &Tilemap::lit, {.group = "Lighting"})
        .field("unshaded", &Tilemap::unshaded)
        .field("light_mask", &Tilemap::lightMask, {.bits = true})
        .field("occluder_mask", &Tilemap::occluderMask, {.bits = true})
        .field("material", &Tilemap::material, {.assetType = "material", .group = "Material"})
        .field("blocks", &Tilemap::blocks, {.hidden = true})
        .field("instance_shader_parameters", &Tilemap::instanceShaderParameters, {.hidden = true})
        .field("instance_shader_values", &Tilemap::instanceShaderValues, {.hidden = true});
}

TileGrid TileGrid::read(const Tilemap& tilemap)
{
    TileGrid grid;
    for (const std::string& text : tilemap.blocks)
    {
        auto block = decodeBlock(text);
        if (!block)
        {
            ++grid.m_skippedBlocks;
            continue;
        }
        grid.m_blocks[{block->first.second, block->first.first}] = block->second;
    }
    return grid;
}

std::uint32_t TileGrid::at(math::IVec2 cell) const noexcept
{
    const auto [key, index] = locate(cell);
    const auto found = m_blocks.find({key.second, key.first});
    return found != m_blocks.end() ? found->second[index] : 0;
}

void TileGrid::set(math::IVec2 cell, std::uint32_t value)
{
    const auto [key, index] = locate(cell);
    const std::pair<std::int32_t, std::int32_t> row{key.second, key.first};
    const auto found = m_blocks.find(row);
    if (found == m_blocks.end())
    {
        if (value != 0)
        {
            m_blocks[row][index] = value;
        }
        return;
    }
    found->second[index] = value;
    if (value == 0 && isEmpty(found->second))
    {
        m_blocks.erase(found);
    }
}

void TileGrid::clear() noexcept
{
    m_blocks.clear();
}

std::vector<TileCell> TileGrid::cells() const
{
    std::vector<TileCell> cells;
    for (const auto& [row, block] : m_blocks)
    {
        addCells(cells, {row.second, row.first}, block);
    }
    return cells;
}

std::size_t TileGrid::count() const noexcept
{
    std::size_t count = 0;
    for (const auto& [row, block] : m_blocks)
    {
        count += static_cast<std::size_t>(std::ranges::count_if(block, [](std::uint32_t cell) { return cell != 0; }));
    }
    return count;
}

std::optional<std::pair<math::IVec2, math::IVec2>> TileGrid::bounds() const
{
    std::optional<std::pair<math::IVec2, math::IVec2>> bounds;
    for (const TileCell& cell : cells())
    {
        if (!bounds)
        {
            bounds = std::pair{cell.cell, cell.cell};
            continue;
        }
        bounds->first = math::min(bounds->first, cell.cell);
        bounds->second = math::max(bounds->second, cell.cell);
    }
    return bounds;
}

std::size_t TileGrid::skippedBlocks() const noexcept
{
    return m_skippedBlocks;
}

void TileGrid::write(Tilemap& tilemap) const
{
    tilemap.blocks.clear();
    for (const auto& [row, block] : m_blocks)
    {
        if (!isEmpty(block))
        {
            tilemap.blocks.push_back(encodeBlock({row.second, row.first}, block));
        }
    }
}

std::vector<TileCell> blockCells(std::string_view block)
{
    std::vector<TileCell> cells;
    if (const auto decoded = decodeBlock(block))
    {
        addCells(cells, decoded->first, decoded->second);
    }
    return cells;
}

std::optional<math::IVec2> blockPlace(std::string_view block)
{
    const std::size_t comma = block.find(',');
    const std::size_t end = comma == std::string_view::npos ? comma : block.find_first_of(",:", comma + 1);
    if (end == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::optional<std::int32_t> x = parseInteger(block.substr(0, comma));
    const std::optional<std::int32_t> y = parseInteger(block.substr(comma + 1, end - comma - 1));
    return x && y ? std::optional(math::IVec2{*x, *y}) : std::nullopt;
}

std::uint32_t tileAt(const Tilemap& tilemap, math::IVec2 cell)
{
    const auto [key, index] = locate(cell);
    const std::string coordinates = std::format("{},{}", key.first, key.second);
    for (const std::string& text : tilemap.blocks)
    {
        if (isBlock(text, coordinates))
        {
            const auto block = decodeBlock(text);
            return block ? block->second[index] : 0;
        }
    }
    return 0;
}

void setTile(Tilemap& tilemap, math::IVec2 cell, std::uint32_t value)
{
    const auto [key, index] = locate(cell);
    const std::string coordinates = std::format("{},{}", key.first, key.second);
    for (auto text = tilemap.blocks.begin(); text != tilemap.blocks.end(); ++text)
    {
        if (!isBlock(*text, coordinates))
        {
            continue;
        }
        auto block = decodeBlock(*text);
        std::array<std::uint32_t, cellCount> cells = block ? block->second : std::array<std::uint32_t, cellCount>{};
        cells[index] = value;
        if (isEmpty(cells))
        {
            tilemap.blocks.erase(text);
        }
        else
        {
            *text = encodeBlock(key, cells);
        }
        return;
    }
    if (value != 0)
    {
        // A new block keeps the order TileGrid writes: rows, then columns.
        TileGrid grid = TileGrid::read(tilemap);
        grid.set(cell, value);
        grid.write(tilemap);
    }
}

std::uint32_t turnedTile(std::uint32_t cell, std::int32_t quarters) noexcept
{
    for (std::int32_t turn = 0; turn < (quarters & 3); ++turn)
    {
        // A quarter counterclockwise swaps the axes of the cell, then mirrors it across.
        const bool flipX = (cell & tileFlipX) != 0;
        const bool flipY = (cell & tileFlipY) != 0;
        cell = (cell & ~(tileFlipX | tileFlipY)) ^ tileTransposed;
        cell |= (flipY ? 0U : tileFlipX) | (flipX ? tileFlipY : 0U);
    }
    return cell;
}

std::uint32_t mirroredTile(std::uint32_t cell, bool acrossX, bool acrossY) noexcept
{
    return cell ^ (acrossX ? tileFlipX : 0U) ^ (acrossY ? tileFlipY : 0U);
}

math::Vec2 turnedPoint(std::uint32_t cell, math::Vec2 point) noexcept
{
    if ((cell & tileTransposed) != 0)
    {
        std::swap(point.x, point.y);
    }
    return {(cell & tileFlipX) != 0 ? -point.x : point.x, (cell & tileFlipY) != 0 ? -point.y : point.y};
}

math::IVec2 cellAt(const Tilemap& tilemap, const math::Mat4& world, math::Vec3 point, const asset::TileGridShape& grid) noexcept
{
    const math::Vec3 local = math::Vec3(math::inverse(cellsToWorld(tilemap, world)) * math::Vec4(point, 1.0f));
    return grid.cellAt(math::Vec2(local));
}

math::Vec3 cellCenter(const Tilemap& tilemap, const math::Mat4& world, math::IVec2 cell, const asset::TileGridShape& grid) noexcept
{
    return math::Vec3(cellsToWorld(tilemap, world) * math::Vec4(grid.middleOf(cell), 0.0f, 1.0f));
}

void placeStamp(TileGrid& grid, const asset::TileGridShape& shape, const asset::TileStamp& stamp, math::IVec2 at)
{
    for (const auto& [cell, value] : stamp.cells)
    {
        if (value != 0)
        {
            grid.set(shape.moved(cell, at), value);
        }
    }
}

void placeStamp(Tilemap& tilemap, const asset::TileGridShape& shape, const asset::TileStamp& stamp, math::IVec2 at)
{
    TileGrid grid = TileGrid::read(tilemap);
    placeStamp(grid, shape, stamp, at);
    grid.write(tilemap);
}

asset::TileStamp turnedStamp(const asset::TileStamp& stamp, const asset::TileGridShape& shape, std::int32_t quarters)
{
    asset::TileStamp turned = stamp;
    if (shape.shape != asset::TileShape::Square)
    {
        return turned;
    }
    for (auto& [cell, value] : turned.cells)
    {
        for (std::int32_t turn = 0; turn < (quarters & 3); ++turn)
        {
            cell = {-cell.y, cell.x};
        }
        value = turnedTile(value, quarters);
    }
    return turned;
}

asset::TileStamp mirroredStamp(const asset::TileStamp& stamp, const asset::TileGridShape& shape, bool acrossX, bool acrossY)
{
    asset::TileStamp mirrored = stamp;
    const math::Vec2 origin = shape.middleOf({0, 0});
    for (auto& [cell, value] : mirrored.cells)
    {
        // Across the middle of the cell (0, 0), as it is seen.
        math::Vec2 middle = shape.middleOf(cell) - origin;
        middle = {acrossX ? -middle.x : middle.x, acrossY ? -middle.y : middle.y};
        cell = shape.cellAt(origin + middle);
        value = mirroredTile(value, acrossX, acrossY);
    }
    return mirrored;
}

} // namespace devex::scene
