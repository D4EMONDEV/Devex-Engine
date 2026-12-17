#include <devex/asset/TileGeometry.hpp>

#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace devex::asset {
namespace {

constexpr std::array<std::string_view, 4> shapeNames{"square", "isometric", "half_offset", "hexagon"};
constexpr std::array<std::string_view, 2> layoutNames{"diamond", "staggered"};
constexpr std::array<std::string_view, 2> axisNames{"horizontal", "vertical"};

template <typename Value, std::size_t count>
[[nodiscard]] std::string_view nameOf(const std::array<std::string_view, count>& names, Value value) noexcept
{
    const auto index = static_cast<std::size_t>(value);
    return index < count ? names[index] : names.front();
}

template <typename Value, std::size_t count>
[[nodiscard]] std::optional<Value> valueOf(const std::array<std::string_view, count>& names, std::string_view text) noexcept
{
    for (std::size_t index = 0; index < count; ++index)
    {
        if (names[index] == text)
        {
            return static_cast<Value>(index);
        }
    }
    return std::nullopt;
}

[[nodiscard]] constexpr std::int32_t odd(std::int32_t value) noexcept
{
    return value & 1;
}

// Half of it, rounded down.
[[nodiscard]] constexpr std::int32_t halved(std::int32_t value) noexcept
{
    return (value - odd(value)) / 2;
}

[[nodiscard]] math::IVec2 floored(math::Vec2 point) noexcept
{
    return {static_cast<std::int32_t>(std::floor(point.x)), static_cast<std::int32_t>(std::floor(point.y))};
}

[[nodiscard]] math::Vec2 swapped(math::Vec2 point) noexcept
{
    return {point.y, point.x};
}

// How far around its middle a point of a hexagon standing on a point is: 1 on its sides.
[[nodiscard]] float hexagonReach(math::Vec2 around) noexcept
{
    const math::Vec2 away = math::abs(around);
    return std::max(away.x * 2.0f, (away.y + away.x * 0.5f) * 2.0f);
}

} // namespace

std::string_view toString(TileShape shape) noexcept
{
    return nameOf(shapeNames, shape);
}

std::string_view toString(TileLayout layout) noexcept
{
    return nameOf(layoutNames, layout);
}

std::string_view toString(TileAxis axis) noexcept
{
    return nameOf(axisNames, axis);
}

std::optional<TileShape> parseTileShape(std::string_view text) noexcept
{
    return valueOf<TileShape>(shapeNames, text);
}

std::optional<TileLayout> parseTileLayout(std::string_view text) noexcept
{
    return valueOf<TileLayout>(layoutNames, text);
}

std::optional<TileAxis> parseTileAxis(std::string_view text) noexcept
{
    return valueOf<TileAxis>(axisNames, text);
}

math::Vec2 TileGridShape::middleOf(math::IVec2 cell) const noexcept
{
    const math::Vec2 at(cell);
    switch (shape)
    {
    case TileShape::Square:
        break;
    case TileShape::Isometric:
        return layout == TileLayout::Diamond
                   ? math::Vec2{(at.x - at.y) * 0.5f, (at.x + at.y + 1.0f) * 0.5f}
                   : math::Vec2{at.x + 0.5f + static_cast<float>(odd(cell.y)) * 0.5f, (at.y + 1.0f) * 0.5f};
    case TileShape::HalfOffset:
        return axis == TileAxis::Horizontal ? math::Vec2{at.x + 0.5f + static_cast<float>(odd(cell.y)) * 0.5f, at.y + 0.5f}
                                            : math::Vec2{at.x + 0.5f, at.y + 0.5f + static_cast<float>(odd(cell.x)) * 0.5f};
    case TileShape::Hexagon:
        // Rows of hexagons fit in each other by a quarter.
        return axis == TileAxis::Horizontal ? math::Vec2{at.x + 0.5f + static_cast<float>(odd(cell.y)) * 0.5f, at.y * 0.75f + 0.5f}
                                            : math::Vec2{at.x * 0.75f + 0.5f, at.y + 0.5f + static_cast<float>(odd(cell.x)) * 0.5f};
    }
    return at + 0.5f;
}

math::IVec2 TileGridShape::cellAt(math::Vec2 point) const noexcept
{
    switch (shape)
    {
    case TileShape::Square:
        break;
    case TileShape::Isometric:
    {
        // Along the two sides of the diamonds, they are squares.
        if (layout == TileLayout::Diamond)
        {
            return floored({point.y + point.x, point.y - point.x});
        }
        const math::IVec2 diamond = floored({point.y + point.x - 0.5f, point.y - point.x + 0.5f});
        const std::int32_t row = diamond.x + diamond.y;
        return {diamond.x - halved(row) - odd(row), row};
    }
    case TileShape::HalfOffset:
        if (axis == TileAxis::Horizontal)
        {
            const auto row = static_cast<std::int32_t>(std::floor(point.y));
            return {static_cast<std::int32_t>(std::floor(point.x - static_cast<float>(odd(row)) * 0.5f)), row};
        }
        else
        {
            const auto column = static_cast<std::int32_t>(std::floor(point.x));
            return {column, static_cast<std::int32_t>(std::floor(point.y - static_cast<float>(odd(column)) * 0.5f))};
        }
    case TileShape::Hexagon:
    {
        // The nearest of those whose box holds the point, which overlap by a quarter.
        const bool rows = axis == TileAxis::Horizontal;
        const math::Vec2 along = rows ? point : swapped(point);
        const auto near = static_cast<std::int32_t>(std::floor(along.y / 0.75f));
        math::IVec2 best{0};
        float closest = std::numeric_limits<float>::max();
        for (std::int32_t row = near - 1; row <= near; ++row)
        {
            const auto column = static_cast<std::int32_t>(std::floor(along.x - static_cast<float>(odd(row)) * 0.5f));
            const math::IVec2 cell = rows ? math::IVec2{column, row} : math::IVec2{row, column};
            const math::Vec2 around = point - middleOf(cell);
            const float reach = hexagonReach(rows ? around : swapped(around));
            if (reach < closest)
            {
                closest = reach;
                best = cell;
            }
        }
        return best;
    }
    }
    return floored(point);
}

std::vector<math::Vec2> TileGridShape::outline() const
{
    switch (shape)
    {
    case TileShape::Square:
    case TileShape::HalfOffset:
        break;
    case TileShape::Isometric:
        return {{0.5f, 0.0f}, {0.0f, 0.5f}, {-0.5f, 0.0f}, {0.0f, -0.5f}};
    case TileShape::Hexagon:
        if (axis == TileAxis::Horizontal)
        {
            return {{0.5f, -0.25f}, {0.5f, 0.25f}, {0.0f, 0.5f}, {-0.5f, 0.25f}, {-0.5f, -0.25f}, {0.0f, -0.5f}};
        }
        return {{0.5f, 0.0f}, {0.25f, 0.5f}, {-0.25f, 0.5f}, {-0.5f, 0.0f}, {-0.25f, -0.5f}, {0.25f, -0.5f}};
    }
    return {{0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}, {-0.5f, -0.5f}};
}

bool TileGridShape::isSide(TileNeighbor neighbor) const noexcept
{
    const auto index = static_cast<std::uint8_t>(neighbor);
    switch (shape)
    {
    case TileShape::Square:
        break;
    case TileShape::Isometric:
        return index % 2 != 0;
    case TileShape::HalfOffset:
    case TileShape::Hexagon:
        // All but the two ways across the lines.
        return axis == TileAxis::Horizontal ? index % 4 != 2 : index % 4 != 0;
    }
    return index % 2 == 0;
}

bool TileGridShape::isCorner(TileNeighbor neighbor) const noexcept
{
    return !hasSixSides() && !isSide(neighbor);
}

math::Vec2 TileGridShape::directionOf(TileNeighbor neighbor) const noexcept
{
    const auto index = static_cast<std::uint8_t>(neighbor);
    static constexpr std::array<math::Vec2, tileNeighborCount> ways{
        math::Vec2{1.0f, 0.0f},  math::Vec2{1.0f, 1.0f},   math::Vec2{0.0f, 1.0f},  math::Vec2{-1.0f, 1.0f},
        math::Vec2{-1.0f, 0.0f}, math::Vec2{-1.0f, -1.0f}, math::Vec2{0.0f, -1.0f}, math::Vec2{1.0f, -1.0f}};
    const math::Vec2 way = ways[index % tileNeighborCount];
    switch (shape)
    {
    case TileShape::Square:
        break;
    case TileShape::Isometric:
        return isSide(neighbor) ? way * 0.25f : way * 0.5f;
    case TileShape::HalfOffset:
    case TileShape::Hexagon:
    {
        if (!isSide(neighbor))
        {
            return way * 0.5f;
        }
        // Halfway to the cell across.
        const float across = shape == TileShape::Hexagon ? 0.375f : 0.5f;
        if (axis == TileAxis::Horizontal)
        {
            return way.y == 0.0f ? way * 0.5f : way * math::Vec2{0.25f, across};
        }
        return way.x == 0.0f ? way * 0.5f : way * math::Vec2{across, 0.25f};
    }
    }
    return way * 0.5f;
}

std::pair<math::Vec2, math::Vec2> TileGridShape::sideOf(TileNeighbor neighbor) const
{
    if (shape == TileShape::HalfOffset)
    {
        // Half of the top or of the bottom of a square touches each of the two cells there.
        const math::Vec2 middle = directionOf(neighbor);
        const bool rows = axis == TileAxis::Horizontal;
        const bool whole = rows ? middle.y == 0.0f : middle.x == 0.0f;
        const float half = whole ? 0.5f : 0.25f;
        const bool upright = rows == whole;
        const math::Vec2 along = upright ? math::Vec2{0.0f, middle.x > 0.0f ? half : -half} : math::Vec2{middle.y > 0.0f ? -half : half, 0.0f};
        return {middle - along, middle + along};
    }
    // The corners of the side whose middle it is.
    const std::vector<math::Vec2> corners = outline();
    const math::Vec2 middle = directionOf(neighbor);
    std::pair<math::Vec2, math::Vec2> side{corners.front(), corners.back()};
    float closest = std::numeric_limits<float>::max();
    for (std::size_t index = 0; index < corners.size(); ++index)
    {
        const math::Vec2 from = corners[index];
        const math::Vec2 to = corners[(index + 1) % corners.size()];
        const math::Vec2 away = (from + to) * 0.5f - middle;
        const float distance = math::dot(away, away);
        if (distance < closest)
        {
            closest = distance;
            side = {from, to};
        }
    }
    return side;
}

std::optional<math::IVec2> TileGridShape::neighborOf(math::IVec2 cell, TileNeighbor neighbor) const noexcept
{
    static constexpr std::array<math::IVec2, tileNeighborCount> straight{math::IVec2{1, 0},  math::IVec2{1, 1},   math::IVec2{0, 1},
                                                                         math::IVec2{-1, 1}, math::IVec2{-1, 0}, math::IVec2{-1, -1},
                                                                         math::IVec2{0, -1}, math::IVec2{1, -1}};
    static constexpr std::array<math::IVec2, tileNeighborCount> turned{math::IVec2{1, -1}, math::IVec2{1, 0},   math::IVec2{1, 1},
                                                                       math::IVec2{0, 1},  math::IVec2{-1, 1}, math::IVec2{-1, 0},
                                                                       math::IVec2{-1, -1}, math::IVec2{0, -1}};
    const math::IVec2 way = straight[static_cast<std::size_t>(neighbor) % tileNeighborCount];
    // From a line to the one beside it, half a cell to a side: the shifted lines are ahead by one on their right.
    const auto beside = [](std::int32_t line, std::int32_t side) { return side > 0 ? odd(line) : odd(line) - 1; };
    switch (shape)
    {
    case TileShape::Square:
        break;
    case TileShape::Isometric:
        if (layout == TileLayout::Diamond)
        {
            return cell + turned[static_cast<std::size_t>(neighbor) % tileNeighborCount];
        }
        if (way.x != 0 && way.y != 0)
        {
            return cell + math::IVec2{beside(cell.y, way.x), way.y};
        }
        return cell + math::IVec2{way.x, way.y * 2};
    case TileShape::HalfOffset:
    case TileShape::Hexagon:
        if (axis == TileAxis::Horizontal)
        {
            if (way.x == 0)
            {
                return std::nullopt;
            }
            return cell + (way.y == 0 ? way : math::IVec2{beside(cell.y, way.x), way.y});
        }
        if (way.y == 0)
        {
            return std::nullopt;
        }
        return cell + (way.x == 0 ? way : math::IVec2{way.x, beside(cell.x, way.y)});
    }
    return cell + way;
}

math::IVec2 TileGridShape::moved(math::IVec2 cell, math::IVec2 to) const noexcept
{
    const bool rows = (shape == TileShape::Isometric && layout == TileLayout::Staggered) || (hasSixSides() && axis == TileAxis::Horizontal);
    const bool columns = hasSixSides() && axis == TileAxis::Vertical;
    math::IVec2 result = cell + to;
    // Two shifted lines make a whole cell.
    result.x += rows && odd(cell.y) != 0 && odd(to.y) != 0 ? 1 : 0;
    result.y += columns && odd(cell.x) != 0 && odd(to.x) != 0 ? 1 : 0;
    return result;
}

math::IVec2 TileGridShape::relativeTo(math::IVec2 cell, math::IVec2 from) const noexcept
{
    const math::IVec2 difference = cell - from;
    // The cell whose move falls on it: the difference, or the one before it.
    return difference - (moved(difference, from) - cell);
}

} // namespace devex::asset
