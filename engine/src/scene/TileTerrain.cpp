#include <devex/scene/TileTerrain.hpp>

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace devex::scene {
namespace {

using asset::noTerrain;
using asset::TileNeighbor;
using asset::tileNeighborCount;

// How much a terrain asked for weighs against the tile chosen: the cells painted, then the tiles
// chosen already, then what the cells around name.
constexpr int paintedWeight = 10;
constexpr int chosenWeight = 5;
constexpr int aroundWeight = 1;

[[nodiscard]] std::uint64_t keyOf(math::IVec2 point) noexcept
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(point.x)) << 32) | static_cast<std::uint32_t>(point.y);
}

// Where cells meet, in sixteenths of a cell: the middle of each, and its sides and corners, shared with the cells across.
[[nodiscard]] math::IVec2 measured(math::Vec2 point) noexcept
{
    return {static_cast<std::int32_t>(std::lround(point.x * 16.0f)), static_cast<std::int32_t>(std::lround(point.y * 16.0f))};
}

[[nodiscard]] math::IVec2 middleOf(const asset::TileGridShape& grid, math::IVec2 cell) noexcept
{
    return measured(grid.middleOf(cell));
}

[[nodiscard]] math::IVec2 pointOf(const asset::TileGridShape& grid, math::IVec2 cell, std::size_t neighbor) noexcept
{
    return measured(grid.middleOf(cell) + grid.directionOf(static_cast<TileNeighbor>(neighbor)));
}

// The side or corner of the cell that a side or corner of its tile falls on, as the cell turns it.
[[nodiscard]] std::size_t turnedNeighbor(std::uint32_t cell, std::size_t neighbor) noexcept
{
    static constexpr std::array<math::IVec2, tileNeighborCount> ways{math::IVec2{1, 0},  math::IVec2{1, 1},   math::IVec2{0, 1},
                                                                     math::IVec2{-1, 1}, math::IVec2{-1, 0}, math::IVec2{-1, -1},
                                                                     math::IVec2{0, -1}, math::IVec2{1, -1}};
    const math::IVec2 way = math::IVec2(turnedPoint(cell, math::Vec2(ways[neighbor])));
    return static_cast<std::size_t>(std::ranges::find(ways, way) - ways.begin());
}

[[nodiscard]] TerrainPattern turned(const TerrainPattern& pattern, std::uint32_t cell) noexcept
{
    TerrainPattern result = pattern;
    for (std::size_t index = 0; index < tileNeighborCount; ++index)
    {
        result.bits[turnedNeighbor(cell, index)] = pattern.bits[index];
    }
    return result;
}

[[nodiscard]] TerrainPattern patternOf(const asset::TileData& tile, const asset::TilesetData& tileset, const asset::TerrainSetData& set) noexcept
{
    TerrainPattern pattern{.terrain = tile.terrain, .bits = tile.terrainBits};
    for (std::size_t index = 0; index < tileNeighborCount; ++index)
    {
        if (!asset::matchesNeighbor(tileset.grid, set.mode, static_cast<TileNeighbor>(index)))
        {
            pattern.bits[index] = noTerrain;
        }
    }
    return pattern;
}

// A pattern the tiles of the set can show, and the cells that show it: a tile, turned or not, with its
// probability.
struct Variant
{
    std::uint32_t cell = 0;
    float probability = 1.0f;
};

struct Candidate
{
    TerrainPattern pattern;
    std::vector<Variant> variants;
    // Whether a tile shows it as it is drawn: those turned only fill the patterns no tile draws.
    bool drawn = false;
};

[[nodiscard]] std::vector<Candidate> candidatesOf(const asset::TilesetData& tileset, std::int32_t terrainSet,
                                                  const asset::TerrainSetData& set)
{
    std::vector<Candidate> candidates;
    const auto add = [&](TerrainPattern pattern, std::uint32_t cell, float probability, bool turns) {
        auto found = std::ranges::find(candidates, pattern, &Candidate::pattern);
        if (found == candidates.end())
        {
            candidates.push_back(Candidate{.pattern = pattern});
            found = candidates.end() - 1;
        }
        if (turns && found->drawn)
        {
            return;
        }
        found->drawn = found->drawn || !turns;
        found->variants.push_back({cell, probability});
    };
    // The mirrors the set allows, then each of them turned by quarters. Those that show a tile the same way count once.
    std::vector<std::uint32_t> turns;
    for (std::int32_t quarters = 0; quarters < (set.rotate && tileset.grid.shape == asset::TileShape::Square ? 4 : 1); ++quarters)
    {
        for (const std::uint32_t mirror : {0U, tileFlipX, tileFlipY, tileFlipX | tileFlipY})
        {
            if (((mirror & tileFlipX) != 0 && !set.mirrorX) || ((mirror & tileFlipY) != 0 && !set.mirrorY))
            {
                continue;
            }
            const std::uint32_t turn = turnedTile(mirror, quarters);
            if (std::ranges::find(turns, turn) == turns.end())
            {
                turns.push_back(turn);
            }
        }
    }
    for (const std::uint32_t turn : turns)
    {
        for (const asset::TileData& tile : tileset.tiles)
        {
            const TerrainPattern pattern = patternOf(tile, tileset, set);
            if (tile.terrainSet != terrainSet || pattern == TerrainPattern{})
            {
                continue;
            }
            add(turned(pattern, turn), (tile.id & tileIdMask) | turn, tile.probability, turn != 0);
        }
    }
    // Emptiness is a pattern too: what cells become when nothing of the terrain reaches them.
    if (std::ranges::find(candidates, TerrainPattern{}, &Candidate::pattern) == candidates.end())
    {
        candidates.push_back(Candidate{.pattern = {}, .variants = {{0, 1.0f}}, .drawn = true});
    }
    return candidates;
}

// The same cell always draws the same variant, so that painting again changes nothing.
[[nodiscard]] std::uint32_t pickVariant(const Candidate& candidate, math::IVec2 cell) noexcept
{
    if (candidate.variants.size() == 1)
    {
        return candidate.variants.front().cell;
    }
    float total = 0.0f;
    for (const Variant& variant : candidate.variants)
    {
        total += variant.probability;
    }
    if (!(total > 0.0f))
    {
        return candidate.variants.front().cell;
    }
    std::uint64_t mixed = keyOf(cell) + 0x9E3779B97F4A7C15ull;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9ull;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBull;
    mixed ^= mixed >> 31;
    float drawn = static_cast<float>(mixed >> 40) / static_cast<float>(1u << 24) * total;
    for (const Variant& variant : candidate.variants)
    {
        drawn -= variant.probability;
        if (drawn < 0.0f)
        {
            return variant.cell;
        }
    }
    return candidate.variants.back().cell;
}

struct Constraint
{
    std::int32_t terrain = noTerrain;
    int weight = 0;
};

} // namespace

std::optional<TerrainPattern> terrainPattern(const asset::TilesetData& tileset, std::int32_t terrainSet, std::uint32_t cell)
{
    if (cell == 0)
    {
        return TerrainPattern{};
    }
    const asset::TerrainSetData* const set = tileset.terrainSet(terrainSet);
    const asset::TileData* const tile = tileset.find(tileIdOf(cell));
    if (set == nullptr || tile == nullptr || tile->terrainSet != terrainSet)
    {
        return std::nullopt;
    }
    return turned(patternOf(*tile, tileset, *set), cell);
}

std::pair<std::int32_t, std::int32_t> terrainOf(const asset::TilesetData& tileset, std::uint32_t cell)
{
    const asset::TileData* const tile = cell != 0 ? tileset.find(tileIdOf(cell)) : nullptr;
    if (tile == nullptr || tileset.terrainSet(tile->terrainSet) == nullptr)
    {
        return {noTerrain, noTerrain};
    }
    return {tile->terrainSet, tile->terrain};
}

std::vector<math::IVec2> paintTerrain(TileGrid& grid, const asset::TilesetData& tileset, std::span<const math::IVec2> cells,
                                      std::int32_t terrainSet, std::int32_t terrain, TerrainPaint mode)
{
    const asset::TerrainSetData* const set = tileset.terrainSet(terrainSet);
    if (set == nullptr || cells.empty() || (terrain != noTerrain && tileset.terrain(terrainSet, terrain) == nullptr))
    {
        return {};
    }
    const std::vector<Candidate> candidates = candidatesOf(tileset, terrainSet, *set);
    if (terrain != noTerrain &&
        std::ranges::none_of(candidates, [&](const Candidate& candidate) { return candidate.pattern.terrain == terrain; }))
    {
        return {};
    }
    const asset::TileGridShape& shape = tileset.grid;
    std::array<bool, tileNeighborCount> matched{};
    for (std::size_t index = 0; index < tileNeighborCount; ++index)
    {
        matched[index] = asset::matchesNeighbor(shape, set->mode, static_cast<TileNeighbor>(index));
    }

    // The cells painted, once each, then those around them, which may change to match.
    std::vector<math::IVec2> order;
    std::unordered_set<std::uint64_t> painted;
    for (const math::IVec2 cell : cells)
    {
        if (painted.insert(keyOf(cell)).second)
        {
            order.push_back(cell);
        }
    }
    const std::size_t paintedCount = order.size();
    std::unordered_set<std::uint64_t> listed = painted;
    for (std::size_t index = 0; index < paintedCount; ++index)
    {
        for (std::size_t neighbor = 0; neighbor < tileNeighborCount; ++neighbor)
        {
            const std::optional<math::IVec2> next = shape.neighborOf(order[index], static_cast<TileNeighbor>(neighbor));
            if (next && listed.insert(keyOf(*next)).second)
            {
                order.push_back(*next);
            }
        }
    }
    // What each of them shows before the change.
    std::unordered_map<std::uint64_t, std::optional<TerrainPattern>> before;
    for (const math::IVec2 cell : order)
    {
        before.emplace(keyOf(cell), terrainPattern(tileset, terrainSet, grid.at(cell)));
    }
    const auto patternBefore = [&](math::IVec2 cell) -> const std::optional<TerrainPattern>& { return before.at(keyOf(cell)); };

    // What the change asks of the points where the cells meet; the first demand of a point stays.
    std::unordered_map<std::uint64_t, Constraint> constraints;
    const auto demand = [&](math::IVec2 point, std::int32_t value, int weight) {
        constraints.try_emplace(keyOf(point), Constraint{value, weight});
    };
    for (std::size_t index = 0; index < paintedCount; ++index)
    {
        demand(middleOf(shape, order[index]), terrain, paintedWeight);
    }
    if (terrain == noTerrain)
    {
        // An emptied cell is empty all around: the cells around lose what joined them to it.
        for (std::size_t index = 0; index < paintedCount; ++index)
        {
            for (std::size_t neighbor = 0; neighbor < tileNeighborCount; ++neighbor)
            {
                if (matched[neighbor])
                {
                    demand(pointOf(shape, order[index], neighbor), noTerrain, paintedWeight);
                }
            }
        }
    }
    else if (mode == TerrainPaint::Connect)
    {
        // The cells painted join the cells painted and those of the terrain around them: across a
        // side when the cell across joins, at a corner when the three cells there join.
        const auto joins = [&](math::IVec2 cell) {
            const std::optional<TerrainPattern>& pattern = patternBefore(cell);
            return painted.contains(keyOf(cell)) || (pattern && pattern->terrain == terrain);
        };
        for (std::size_t index = 0; index < paintedCount; ++index)
        {
            const math::IVec2 cell = order[index];
            for (std::size_t neighbor = 0; neighbor < tileNeighborCount; ++neighbor)
            {
                const auto across = [&](std::size_t way) {
                    const std::optional<math::IVec2> beside = shape.neighborOf(cell, static_cast<TileNeighbor>(way % tileNeighborCount));
                    return beside && joins(*beside);
                };
                // The sides that meet at a corner are the ways before it and after it.
                if (matched[neighbor] && across(neighbor) &&
                    (!shape.isCorner(static_cast<TileNeighbor>(neighbor)) || (across(neighbor + 1) && across(neighbor + tileNeighborCount - 1))))
                {
                    demand(pointOf(shape, cell, neighbor), terrain, paintedWeight);
                }
            }
        }
    }
    else
    {
        // A path joins each cell to the one after it, when they touch.
        for (std::size_t index = 1; index < cells.size(); ++index)
        {
            for (std::size_t neighbor = 0; neighbor < tileNeighborCount; ++neighbor)
            {
                if (matched[neighbor] && shape.neighborOf(cells[index - 1], static_cast<TileNeighbor>(neighbor)) == cells[index])
                {
                    demand(pointOf(shape, cells[index - 1], neighbor), terrain, paintedWeight);
                }
            }
        }
    }
    // The other sides and corners of the cells painted take the terrain most cells meeting there
    // name; on a tie, the one a cell left as it is names, then a terrain rather than none.
    for (std::size_t index = 0; index < paintedCount; ++index)
    {
        for (std::size_t neighbor = 0; neighbor < tileNeighborCount; ++neighbor)
        {
            const math::IVec2 point = pointOf(shape, order[index], neighbor);
            if (!matched[neighbor] || constraints.contains(keyOf(point)))
            {
                continue;
            }
            struct Tally
            {
                std::int32_t terrain;
                int count;
                bool kept;
            };
            std::vector<Tally> tallies;
            // The cells that meet there: the one painted, and those around it.
            std::vector<std::pair<math::IVec2, std::size_t>> meeting;
            for (std::size_t around = 0; around <= tileNeighborCount; ++around)
            {
                const std::optional<math::IVec2> beside =
                    around == tileNeighborCount ? std::optional(order[index]) : shape.neighborOf(order[index], static_cast<TileNeighbor>(around));
                for (std::size_t from = 0; beside && from < tileNeighborCount; ++from)
                {
                    if (matched[from] && pointOf(shape, *beside, from) == point)
                    {
                        meeting.emplace_back(*beside, from);
                    }
                }
            }
            for (const auto& [cell, from] : meeting)
            {
                const std::optional<TerrainPattern>& pattern = patternBefore(cell);
                const std::int32_t named = pattern ? pattern->bits[from] : noTerrain;
                auto tally = std::ranges::find(tallies, named, &Tally::terrain);
                if (tally == tallies.end())
                {
                    tallies.push_back({named, 0, false});
                    tally = tallies.end() - 1;
                }
                ++tally->count;
                tally->kept = tally->kept || !painted.contains(keyOf(cell));
            }
            const auto rank = [](const Tally& tally) {
                return tally.count * 4 + (tally.kept ? 2 : 0) + (tally.terrain != noTerrain ? 1 : 0);
            };
            const Tally* best = nullptr;
            for (const Tally& tally : tallies)
            {
                if (best == nullptr || rank(tally) > rank(*best) || (rank(tally) == rank(*best) && tally.terrain < best->terrain))
                {
                    best = &tally;
                }
            }
            if (best != nullptr)
            {
                demand(point, best->terrain, aroundWeight);
            }
        }
    }

    // Each cell in turn takes the pattern that breaks the lightest demands, keeping what nothing
    // asks of; what it takes binds the cells after it.
    std::vector<std::pair<math::IVec2, const Candidate*>> chosen;
    for (std::size_t index = 0; index < order.size(); ++index)
    {
        const math::IVec2 cell = order[index];
        const std::optional<TerrainPattern>& current = patternBefore(cell);
        if (!current && index >= paintedCount)
        {
            // The tile of another set, or of none, stays.
            continue;
        }
        const TerrainPattern kept = current.value_or(TerrainPattern{});
        const Candidate* best = nullptr;
        int bestScore = INT_MAX;
        for (const Candidate& candidate : candidates)
        {
            int score = 0;
            bool valid = true;
            const auto check = [&](math::IVec2 point, std::int32_t shown, std::int32_t previous) {
                const auto found = constraints.find(keyOf(point));
                if (found != constraints.end())
                {
                    score += found->second.terrain != shown ? found->second.weight : 0;
                }
                else if (shown != previous)
                {
                    valid = false;
                }
            };
            check(middleOf(shape, cell), candidate.pattern.terrain, kept.terrain);
            for (std::size_t neighbor = 0; neighbor < tileNeighborCount && valid; ++neighbor)
            {
                if (matched[neighbor])
                {
                    check(pointOf(shape, cell, neighbor), candidate.pattern.bits[neighbor], kept.bits[neighbor]);
                }
            }
            if (valid && (score < bestScore || (score == bestScore && current && candidate.pattern == *current)))
            {
                best = &candidate;
                bestScore = score;
            }
        }
        if (best == nullptr)
        {
            continue;
        }
        constraints[keyOf(middleOf(shape, cell))] = {best->pattern.terrain, chosenWeight};
        for (std::size_t neighbor = 0; neighbor < tileNeighborCount; ++neighbor)
        {
            if (matched[neighbor])
            {
                constraints[keyOf(pointOf(shape, cell, neighbor))] = {best->pattern.bits[neighbor], chosenWeight};
            }
        }
        chosen.emplace_back(cell, best);
    }

    // A cell whose tile shows the pattern already keeps it, the variant chosen by hand too.
    std::vector<math::IVec2> changed;
    for (const auto& [cell, candidate] : chosen)
    {
        const std::optional<TerrainPattern>& current = patternBefore(cell);
        if (current && *current == candidate->pattern)
        {
            continue;
        }
        const std::uint32_t value = pickVariant(*candidate, cell);
        if (value != grid.at(cell))
        {
            grid.set(cell, value);
            changed.push_back(cell);
        }
    }
    return changed;
}

std::vector<math::IVec2> paintTerrain(Tilemap& tilemap, const asset::TilesetData& tileset, std::span<const math::IVec2> cells,
                                      std::int32_t terrainSet, std::int32_t terrain, TerrainPaint mode)
{
    TileGrid grid = TileGrid::read(tilemap);
    std::vector<math::IVec2> changed = paintTerrain(grid, tileset, cells, terrainSet, terrain, mode);
    if (!changed.empty())
    {
        grid.write(tilemap);
    }
    return changed;
}

} // namespace devex::scene
