#include "TileBrushes.hpp"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <optional>
#include <set>
#include <utility>

namespace devex::tools::detail {
namespace {

using math::IVec2;
using math::Vec2;

[[nodiscard]] constexpr std::int32_t floorDivide(std::int32_t value, std::int32_t divisor) noexcept
{
    return value >= 0 ? value / divisor : -((-value + divisor - 1) / divisor);
}

[[nodiscard]] std::uint64_t mixed(std::uint64_t value) noexcept
{
    value += 0x9E3779B97F4A7C15ull;
    value = (value ^ (value >> 30)) * 0xBF58476D1CE4E5B9ull;
    value = (value ^ (value >> 27)) * 0x94D049BB133111EBull;
    return value ^ (value >> 31);
}

[[nodiscard]] std::pair<std::int32_t, std::int32_t> keyOf(IVec2 cell) noexcept
{
    return {cell.x, cell.y};
}

// The side of a cell whose neighbour comes the nearest to a place.
[[nodiscard]] IVec2 stepTowards(const asset::TileGridShape& shape, IVec2 cell, Vec2 place)
{
    IVec2 best = cell;
    float closest = std::numeric_limits<float>::max();
    for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
    {
        const auto way = static_cast<asset::TileNeighbor>(index);
        const std::optional<IVec2> across = shape.isSide(way) ? shape.neighborOf(cell, way) : std::nullopt;
        if (!across)
        {
            continue;
        }
        const Vec2 away = shape.middleOf(*across) - place;
        const float distance = math::dot(away, away);
        if (distance < closest)
        {
            closest = distance;
            best = *across;
        }
    }
    return best;
}

} // namespace

std::vector<IVec2> cellsBetween(const asset::TileGridShape& shape, IVec2 from, IVec2 to)
{
    std::vector<IVec2> cells{from};
    if (shape.shape == asset::TileShape::Square)
    {
        const IVec2 delta = math::abs(to - from);
        const IVec2 step{to.x > from.x ? 1 : -1, to.y > from.y ? 1 : -1};
        std::int32_t error = delta.x - delta.y;
        for (IVec2 cell = from; cell != to;)
        {
            const std::int32_t twice = error * 2;
            if (twice > -delta.y)
            {
                error -= delta.y;
                cell.x += step.x;
            }
            if (twice < delta.x)
            {
                error += delta.x;
                cell.y += step.y;
            }
            cells.push_back(cell);
        }
        return cells;
    }
    // The cells a straight line goes through, read often enough to miss none but the tips of their corners.
    const Vec2 start = shape.middleOf(from);
    const Vec2 end = shape.middleOf(to);
    const int steps = static_cast<int>(std::ceil(math::length(end - start) * 4.0f)) + 1;
    for (int step = 1; step <= steps; ++step)
    {
        const IVec2 cell = shape.cellAt(math::mix(start, end, static_cast<float>(step) / static_cast<float>(steps)));
        if (cell != cells.back())
        {
            cells.push_back(cell);
        }
    }
    if (cells.back() != to)
    {
        cells.push_back(to);
    }
    return cells;
}

std::vector<IVec2> stepsBetween(const asset::TileGridShape& shape, IVec2 from, IVec2 to)
{
    std::vector<IVec2> cells{from};
    if (shape.shape == asset::TileShape::Square)
    {
        const IVec2 delta = math::abs(to - from);
        const IVec2 step{to.x > from.x ? 1 : -1, to.y > from.y ? 1 : -1};
        IVec2 cell = from;
        for (std::int32_t x = 0, y = 0; x < delta.x || y < delta.y;)
        {
            // Steps along the axis that lags behind the straight line.
            if ((1 + 2 * x) * delta.y < (1 + 2 * y) * delta.x)
            {
                cell.x += step.x;
                ++x;
            }
            else
            {
                cell.y += step.y;
                ++y;
            }
            cells.push_back(cell);
        }
        return cells;
    }
    // Each step brings the path nearer to its end; the count only guards against a shape that would not.
    const Vec2 end = shape.middleOf(to);
    for (std::size_t guard = 0; cells.back() != to && guard < maxFilledCells; ++guard)
    {
        cells.push_back(stepTowards(shape, cells.back(), end));
    }
    return cells;
}

std::vector<IVec2> cellsWithin(IVec2 from, IVec2 to)
{
    const IVec2 low = math::min(from, to);
    const IVec2 high = math::max(from, to);
    std::vector<IVec2> cells;
    for (std::int32_t y = low.y; y <= high.y; ++y)
    {
        for (std::int32_t x = low.x; x <= high.x; ++x)
        {
            cells.push_back({x, y});
        }
    }
    return cells;
}

std::vector<IVec2> regionOf(const scene::TileGrid& grid, const asset::TileGridShape& shape, IVec2 start,
                            const std::function<bool(std::uint32_t cell)>& same)
{
    const std::optional<std::pair<IVec2, IVec2>> bounds = grid.bounds();
    const auto outside = [&bounds](IVec2 cell) {
        return !bounds || cell.x < bounds->first.x || cell.y < bounds->first.y || cell.x > bounds->second.x || cell.y > bounds->second.y;
    };
    const bool empty = grid.at(start) == 0;
    if (empty && outside(start))
    {
        return {start};
    }
    std::vector<IVec2> region;
    std::deque<IVec2> pending{start};
    std::set<std::pair<std::int32_t, std::int32_t>> seen{keyOf(start)};
    while (!pending.empty() && region.size() < maxFilledCells)
    {
        const IVec2 cell = pending.front();
        pending.pop_front();
        region.push_back(cell);
        for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
        {
            const auto way = static_cast<asset::TileNeighbor>(index);
            const std::optional<IVec2> next = shape.isSide(way) ? shape.neighborOf(cell, way) : std::nullopt;
            if (next && !(empty && outside(*next)) && same(grid.at(*next)) && seen.insert(keyOf(*next)).second)
            {
                pending.push_back(*next);
            }
        }
    }
    return region;
}

std::pair<IVec2, IVec2> TileBrush::box() const noexcept
{
    if (stamp == nullptr || stamp->cells.empty())
    {
        return {IVec2{0}, IVec2{1}};
    }
    IVec2 low = stamp->cells.front().first;
    IVec2 high = low;
    for (const auto& [cell, value] : stamp->cells)
    {
        low = math::min(low, cell);
        high = math::max(high, cell);
    }
    return {low, high - low + 1};
}

std::uint32_t TileBrush::at(IVec2 cell) const
{
    if (stamp == nullptr || stamp->cells.empty())
    {
        return 0;
    }
    if (stamp->cells.size() == 1)
    {
        return stamp->cells.front().second;
    }
    if (scatter)
    {
        float total = 0.0f;
        const auto weightOf = [this](std::uint32_t value) {
            const asset::TileData* const tile = tileset != nullptr ? tileset->find(scene::tileIdOf(value)) : nullptr;
            return value == 0 ? 0.0f : tile != nullptr ? tile->probability : 1.0f;
        };
        for (const auto& [place, value] : stamp->cells)
        {
            total += weightOf(value);
        }
        const std::uint64_t drawn = mixed((static_cast<std::uint64_t>(static_cast<std::uint32_t>(cell.x)) << 32 | static_cast<std::uint32_t>(cell.y)) ^
                                          mixed(seed));
        float left = static_cast<float>(drawn >> 40) / static_cast<float>(1U << 24) * total;
        for (const auto& [place, value] : stamp->cells)
        {
            left -= weightOf(value);
            if (left < 0.0f)
            {
                return value;
            }
        }
        return stamp->cells.front().second;
    }
    const auto [low, size] = box();
    const IVec2 away = shape.relativeTo(cell, anchor) - low;
    const IVec2 place = low + IVec2{away.x - floorDivide(away.x, size.x) * size.x, away.y - floorDivide(away.y, size.y) * size.y};
    const auto found = std::ranges::find(stamp->cells, place, [](const auto& entry) { return entry.first; });
    return found != stamp->cells.end() ? found->second : 0;
}

std::vector<IVec2> TileBrush::around(IVec2 cell) const
{
    if (stamp == nullptr || stamp->cells.size() <= 1 || scatter)
    {
        return {cell};
    }
    const auto [low, size] = box();
    const IVec2 away = shape.relativeTo(cell, anchor) - low;
    const IVec2 corner{floorDivide(away.x, size.x) * size.x, floorDivide(away.y, size.y) * size.y};
    std::vector<IVec2> cells;
    cells.reserve(stamp->cells.size());
    for (const auto& [place, value] : stamp->cells)
    {
        cells.push_back(shape.moved(corner + place, anchor));
    }
    return cells;
}

void TileBrush::paint(scene::TileGrid& grid, std::span<const IVec2> cells) const
{
    for (const IVec2 cell : cells)
    {
        if (const std::uint32_t value = at(cell); value != 0)
        {
            grid.set(cell, value);
        }
    }
}

asset::TileStamp stampOf(const scene::TileGrid& grid, const asset::TileGridShape& shape, std::span<const IVec2> cells)
{
    asset::TileStamp stamp;
    std::optional<IVec2> low;
    for (const IVec2 cell : cells)
    {
        if (grid.at(cell) != 0)
        {
            low = low ? math::min(*low, cell) : cell;
        }
    }
    for (const IVec2 cell : cells)
    {
        if (const std::uint32_t value = grid.at(cell); value != 0)
        {
            stamp.cells.emplace_back(shape.relativeTo(cell, *low), value);
        }
    }
    return stamp;
}

asset::TileStamp centered(const asset::TileStamp& stamp, const asset::TileGridShape& shape)
{
    const auto [low, size] = TileBrush{.shape = shape, .stamp = &stamp}.box();
    const IVec2 middle = low + (size - 1) / 2;
    asset::TileStamp moved = stamp;
    for (auto& [cell, value] : moved.cells)
    {
        cell = shape.relativeTo(cell, middle);
    }
    return moved;
}

std::vector<std::pair<Vec2, Vec2>> outlineOf(const asset::TileGridShape& shape, std::span<const IVec2> cells)
{
    std::set<std::pair<std::int32_t, std::int32_t>> region;
    for (const IVec2 cell : cells)
    {
        region.insert(keyOf(cell));
    }
    std::vector<std::pair<Vec2, Vec2>> sides;
    for (const auto& [x, y] : region)
    {
        for (std::size_t index = 0; index < asset::tileNeighborCount; ++index)
        {
            const auto way = static_cast<asset::TileNeighbor>(index);
            const std::optional<IVec2> across = shape.isSide(way) ? shape.neighborOf({x, y}, way) : std::nullopt;
            if (across && !region.contains(keyOf(*across)))
            {
                const auto [from, to] = shape.sideOf(way);
                const Vec2 middle = shape.middleOf({x, y});
                sides.emplace_back(middle + from, middle + to);
            }
        }
    }
    return sides;
}

} // namespace devex::tools::detail
