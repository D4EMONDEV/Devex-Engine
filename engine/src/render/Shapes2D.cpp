#include <devex/render/Shapes2D.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <utility>

namespace devex::render {
namespace {

// Twice the area of a triangle, positive counterclockwise.
[[nodiscard]] double turn(math::Vec2 a, math::Vec2 b, math::Vec2 c) noexcept
{
    return (static_cast<double>(b.x) - a.x) * (static_cast<double>(c.y) - a.y) -
           (static_cast<double>(b.y) - a.y) * (static_cast<double>(c.x) - a.x);
}

[[nodiscard]] math::Vec2 leftOf(math::Vec2 direction) noexcept
{
    return {-direction.y, direction.x};
}

[[nodiscard]] float cross(math::Vec2 a, math::Vec2 b) noexcept
{
    return a.x * b.y - a.y * b.x;
}

// A point of the line as it is drawn: how far along it, and half its width there.
struct Station
{
    math::Vec2 position{0.0f};
    float distance = 0.0f;
    float half = 0.0f;
};

// Where the sides of a segment stand at one of its ends.
struct Sides
{
    math::Vec2 left{0.0f};
    math::Vec2 right{0.0f};
};

// The points without those that stand on the one before, which have no direction, or on the first one of a closed line.
[[nodiscard]] std::vector<math::Vec2> withoutRepeats(std::span<const math::Vec2> points, bool closed)
{
    constexpr float nearest = 1.0e-5f;
    std::vector<math::Vec2> kept;
    kept.reserve(points.size());
    for (const math::Vec2 point : points)
    {
        if (std::isfinite(point.x) && std::isfinite(point.y) && (kept.empty() || math::distance(kept.back(), point) > nearest))
        {
            kept.push_back(point);
        }
    }
    while (closed && kept.size() > 1 && math::distance(kept.front(), kept.back()) <= nearest)
    {
        kept.pop_back();
    }
    return kept;
}

} // namespace

std::vector<std::uint32_t> triangulate(std::span<const math::Vec2> outline)
{
    std::vector<std::uint32_t> triangles;
    if (outline.size() < 3)
    {
        return triangles;
    }
    double area = 0.0;
    for (std::size_t index = 0; index < outline.size(); ++index)
    {
        area += turn({}, outline[index], outline[(index + 1) % outline.size()]);
    }
    if (!std::isfinite(area) || area == 0.0)
    {
        return triangles;
    }
    // Counterclockwise, then the corners that hold no other point are cut off one after the other.
    std::vector<std::uint32_t> remaining(outline.size());
    std::iota(remaining.begin(), remaining.end(), 0U);
    if (area < 0.0)
    {
        std::ranges::reverse(remaining);
    }
    triangles.reserve((outline.size() - 2) * 3);
    const double flat = std::abs(area) * 1.0e-12;
    // Where the last corner was cut: going on from there rather than from the start leaves fewer thin triangles.
    std::size_t start = 0;
    while (remaining.size() > 3)
    {
        const std::size_t count = remaining.size();
        std::size_t chosen = count;
        bool draws = true;
        for (std::size_t offset = 0; offset < count && chosen == count; ++offset)
        {
            const std::size_t at = (start + offset) % count;
            const math::Vec2 a = outline[remaining[(at + count - 1) % count]];
            const math::Vec2 b = outline[remaining[at]];
            const math::Vec2 c = outline[remaining[(at + 1) % count]];
            const double corner = turn(a, b, c);
            if (std::abs(corner) <= flat)
            {
                // A point on the side, or a spike without area: nothing to draw there.
                chosen = at;
                draws = false;
                break;
            }
            if (corner < 0.0)
            {
                continue;
            }
            const bool holds = std::ranges::any_of(remaining, [&](std::uint32_t index) {
                const math::Vec2 p = outline[index];
                return p != a && p != b && p != c && turn(a, b, p) >= 0.0 && turn(b, c, p) >= 0.0 && turn(c, a, p) >= 0.0;
            });
            if (!holds)
            {
                chosen = at;
            }
        }
        if (chosen == count)
        {
            // It crosses itself: any corner, so that the rest is drawn.
            chosen = start % count;
        }
        if (draws)
        {
            triangles.insert(triangles.end(),
                             {remaining[(chosen + count - 1) % count], remaining[chosen], remaining[(chosen + 1) % count]});
        }
        remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(chosen));
        start = chosen;
    }
    if (std::abs(turn(outline[remaining[0]], outline[remaining[1]], outline[remaining[2]])) > flat)
    {
        triangles.insert(triangles.end(), remaining.begin(), remaining.end());
    }
    return triangles;
}

void buildLine(std::span<const math::Vec2> points, const LineShape& shape, std::vector<RenderShapePatch>& patches)
{
    const bool closed = shape.closed && points.size() > 2;
    std::vector<math::Vec2> path = withoutRepeats(points, closed);
    const float halfWidth = shape.width * 0.5f;
    if (path.size() < 2 || !(halfWidth > 0.0f) || !std::isfinite(halfWidth))
    {
        return;
    }
    const bool loops = closed && path.size() > 2;
    const auto scaleAt = [&shape](float share) { return shape.widthAt ? std::max(shape.widthAt(share), 0.0f) : 1.0f; };
    // A square end is the line itself going on for half its width.
    if (!loops && shape.beginCap == ShapeCap::Box)
    {
        path.front() -= math::normalize(path[1] - path[0]) * halfWidth * scaleAt(0.0f);
    }
    if (!loops && shape.endCap == ShapeCap::Box)
    {
        path.back() += math::normalize(path.back() - path[path.size() - 2]) * halfWidth * scaleAt(1.0f);
    }
    if (loops)
    {
        // The first point again, at the other end of the distances.
        path.push_back(path.front());
    }
    float total = 0.0f;
    for (std::size_t index = 1; index < path.size(); ++index)
    {
        total += math::distance(path[index - 1], path[index]);
    }
    if (!(total > 0.0f))
    {
        return;
    }

    // Where the width or the color bends between two points, a point more lets it.
    std::vector<float> bends;
    const auto bendEvery = [&](std::size_t parts) {
        for (std::size_t part = 1; part < parts; ++part)
        {
            bends.push_back(total * static_cast<float>(part) / static_cast<float>(parts));
        }
    };
    if (shape.widthAt)
    {
        bendEvery(32);
    }
    if (shape.gradient.size() > 2)
    {
        bendEvery(shape.gradient.size() - 1);
    }
    std::ranges::sort(bends);
    std::vector<Station> line;
    line.reserve(path.size() + bends.size());
    float travelled = 0.0f;
    std::size_t bend = 0;
    const auto station = [&](math::Vec2 position, float distance) {
        line.push_back({.position = position, .distance = distance, .half = halfWidth * scaleAt(std::clamp(distance / total, 0.0f, 1.0f))});
    };
    station(path.front(), 0.0f);
    for (std::size_t index = 1; index < path.size(); ++index)
    {
        const float length = math::distance(path[index - 1], path[index]);
        // Not on a point that is there already.
        const float apart = total * 1.0e-4f;
        for (; bend < bends.size() && bends[bend] < travelled + length - apart; ++bend)
        {
            if (bends[bend] > line.back().distance + apart)
            {
                station(math::mix(path[index - 1], path[index], (bends[bend] - travelled) / length), bends[bend]);
            }
        }
        travelled += length;
        station(path[index], index + 1 == path.size() ? total : travelled);
    }

    const std::size_t segments = line.size() - 1;
    std::vector<math::Vec2> directions(segments);
    for (std::size_t segment = 0; segment < segments; ++segment)
    {
        directions[segment] = math::normalize(line[segment + 1].position - line[segment].position);
    }

    float tile = shape.tileLength;
    if (tile > 0.0f && loops)
    {
        tile = total / std::max(std::round(total / tile), 1.0f);
    }
    const auto along = [&](float distance) { return distance / (tile > 0.0f ? tile : total); };
    const auto colorAt = [&](float distance) {
        if (shape.gradient.empty())
        {
            return math::Vec4{1.0f};
        }
        const float place = std::clamp(distance / total, 0.0f, 1.0f) * static_cast<float>(shape.gradient.size() - 1);
        const auto first = std::min(static_cast<std::size_t>(place), shape.gradient.size() - 1);
        const std::size_t second = std::min(first + 1, shape.gradient.size() - 1);
        return math::mix(shape.gradient[first], shape.gradient[second], place - static_cast<float>(first));
    };
    const int round = std::clamp(shape.roundPrecision, 1, 64);

    // The sides of each segment at its two ends, squared, then brought together where two segments meet.
    std::vector<Sides> starts(segments);
    std::vector<Sides> ends(segments);
    for (std::size_t segment = 0; segment < segments; ++segment)
    {
        const math::Vec2 left = leftOf(directions[segment]);
        starts[segment] = {line[segment].position + left * line[segment].half, line[segment].position - left * line[segment].half};
        ends[segment] = {line[segment + 1].position + left * line[segment + 1].half, line[segment + 1].position - left * line[segment + 1].half};
    }
    const auto meet = [&](std::size_t before, std::size_t after, const Station& at) {
        const math::Vec2 from = directions[before];
        const math::Vec2 to = directions[after];
        const float bending = cross(from, to);
        const float facing = math::dot(from, to);
        if (std::abs(bending) < 1.0e-4f && facing > 0.0f)
        {
            return;
        }
        // Turning left, its left is the inside of the corner.
        const float inside = bending >= 0.0f ? 1.0f : -1.0f;
        const math::Vec2 sum = leftOf(from) + leftOf(to);
        const float sumLength = math::length(sum);
        // The sides cross on the line between the two directions, 1 / cos of half the turn away.
        const float cosine = sumLength * 0.5f;
        const math::Vec2 bisector = sumLength > 1.0e-5f ? sum / sumLength : math::Vec2{0.0f};
        const float reach = cosine > 1.0e-4f ? at.half / cosine : 0.0f;
        const float sine = std::sqrt(std::max(1.0f - cosine * cosine, 0.0f));
        const float shortest = std::min(math::distance(line[before].position, line[before + 1].position),
                                        math::distance(line[after].position, line[after + 1].position));
        const bool crosses = cosine > 1.0e-4f && reach * sine < shortest;
        math::Vec2& innerEnd = inside > 0.0f ? ends[before].left : ends[before].right;
        math::Vec2& innerStart = inside > 0.0f ? starts[after].left : starts[after].right;
        math::Vec2& outerEnd = inside > 0.0f ? ends[before].right : ends[before].left;
        math::Vec2& outerStart = inside > 0.0f ? starts[after].right : starts[after].left;
        math::Vec2 hub = at.position;
        if (crosses)
        {
            hub = at.position + bisector * reach * inside;
            innerEnd = hub;
            innerStart = hub;
        }
        if (shape.joint == ShapeJoint::Sharp && cosine > 1.0e-4f && 1.0f / cosine <= std::max(shape.sharpLimit, 1.0f))
        {
            outerEnd = at.position - bisector * reach * inside;
            outerStart = outerEnd;
            return;
        }
        // The corner: one triangle, or a fan along the arc, from where the sides meet inside.
        const float innerV = inside > 0.0f ? 0.0f : 1.0f;
        const math::Vec2 hubUv{along(at.distance), crosses ? innerV : 0.5f};
        const math::Vec2 rimUv{along(at.distance), 1.0f - innerV};
        const math::Vec4 color = colorAt(at.distance);
        const auto corner = [&](math::Vec2 first, math::Vec2 second) {
            patches.push_back({.points = {hub, first, second, second},
                               .uvs = {hubUv, rimUv, rimUv},
                               .colors = {color, color, color},
                               .fadedEdges = shape.faded ? patchSecondEdge : std::uint8_t{0}});
        };
        if (shape.joint != ShapeJoint::Round)
        {
            corner(outerEnd, outerStart);
            return;
        }
        const math::Vec2 spoke = outerEnd - at.position;
        const float angle = std::atan2(cross(from, to), facing);
        const int steps = std::max(1, static_cast<int>(std::ceil(std::abs(angle) / std::numbers::pi_v<float> * static_cast<float>(round))));
        math::Vec2 previous = outerEnd;
        for (int step = 1; step <= steps; ++step)
        {
            const float turned = angle * static_cast<float>(step) / static_cast<float>(steps);
            const math::Vec2 next = step == steps ? outerStart
                                                  : at.position + math::Vec2{spoke.x * std::cos(turned) - spoke.y * std::sin(turned),
                                                                             spoke.x * std::sin(turned) + spoke.y * std::cos(turned)};
            corner(previous, next);
            previous = next;
        }
    };
    for (std::size_t segment = 0; segment + 1 < segments; ++segment)
    {
        meet(segment, segment + 1, line[segment + 1]);
    }
    if (loops)
    {
        meet(segments - 1, 0, line.front());
    }

    for (std::size_t segment = 0; segment < segments; ++segment)
    {
        const Station& from = line[segment];
        const Station& to = line[segment + 1];
        std::uint8_t faded = 0;
        if (shape.faded)
        {
            faded = patchFirstEdge | patchThirdEdge;
            faded |= !loops && segment == 0 && shape.beginCap != ShapeCap::Round ? patchFourthEdge : std::uint8_t{0};
            faded |= !loops && segment + 1 == segments && shape.endCap != ShapeCap::Round ? patchSecondEdge : std::uint8_t{0};
        }
        const math::Vec4 last = colorAt(to.distance);
        patches.push_back({.points = {starts[segment].left, ends[segment].left, ends[segment].right, starts[segment].right},
                           .uvs = {math::Vec2{along(from.distance), 0.0f}, math::Vec2{along(to.distance), 0.0f}, math::Vec2{along(to.distance), 1.0f}},
                           .colors = {colorAt(from.distance), last, last},
                           .fadedEdges = faded});
    }

    // A round end is a half disc, whose texture goes on from the line.
    const auto roundEnd = [&](const Station& at, math::Vec2 outwards, math::Vec2 forwards) {
        if (!(at.half > 0.0f))
        {
            return;
        }
        const math::Vec2 left = leftOf(forwards);
        const math::Vec4 color = colorAt(at.distance);
        const float perMeter = along(1.0f);
        const auto uvOf = [&](math::Vec2 offset) {
            return math::Vec2{along(at.distance) + math::dot(offset, forwards) * perMeter, 0.5f - math::dot(offset, left) / (2.0f * at.half)};
        };
        const math::Vec2 side = leftOf(outwards);
        math::Vec2 previous = side * at.half;
        for (int step = 1; step <= round; ++step)
        {
            const float angle = std::numbers::pi_v<float> * static_cast<float>(step) / static_cast<float>(round);
            const math::Vec2 next = (side * std::cos(angle) + outwards * std::sin(angle)) * at.half;
            patches.push_back({.points = {at.position, at.position + previous, at.position + next, at.position + next},
                               .uvs = {uvOf(math::Vec2{0.0f}), uvOf(previous), uvOf(next)},
                               .colors = {color, color, color},
                               .fadedEdges = shape.faded ? patchSecondEdge : std::uint8_t{0}});
            previous = next;
        }
    };
    if (!loops && shape.beginCap == ShapeCap::Round)
    {
        roundEnd(line.front(), -directions.front(), directions.front());
    }
    if (!loops && shape.endCap == ShapeCap::Round)
    {
        roundEnd(line.back(), directions.back(), directions.back());
    }
}

} // namespace devex::render
