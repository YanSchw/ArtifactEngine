#include "NavMesh.h"
#include "Core/Log.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <limits>
#include <queue>
#include <sstream>
#include <unordered_map>

static constexpr float s_NavMeshEpsilon = 1e-4f;
static constexpr float s_NavMeshLinkOverlap = 1e-3f;

static float NavMeshCross2(const Vec3& InA, const Vec3& InB) {
    return InA.x * InB.z - InA.z * InB.x;
}

static float NavMeshDistanceSquared2(const Vec3& InA, const Vec3& InB) {
    const float dx = InA.x - InB.x;
    const float dz = InA.z - InB.z;
    return dx * dx + dz * dz;
}

static bool NavMeshNearlyEqual(const Vec3& InA, const Vec3& InB) {
    return glm::dot(InA - InB, InA - InB) < 1e-6f;
}

NavMesh::NavMesh(const NavMeshAgentParams& InAgent, float InVoxelSize, Array<Vec3> InVertices, const Array<Array<int32_t>>& InPolygons)
    : m_Agent(InAgent), m_VoxelSize(InVoxelSize), m_Vertices(std::move(InVertices)) {
    for (const Array<int32_t>& vertices : InPolygons) {
        Polygon polygon;
        polygon.Vertices = vertices;
        m_Polygons.Add(polygon);
    }
    Build();
}

static bool ParseNavMeshFloat(const String& InToken, float& OutValue) {
    char* end = nullptr;
    OutValue = std::strtof(InToken.c_str(), &end);
    return !InToken.empty() && end == InToken.c_str() + InToken.size();
}

std::shared_ptr<NavMesh> NavMesh::FromObj(const String& InObj) {
    std::shared_ptr<NavMesh> navMesh = std::make_shared<NavMesh>();
    std::istringstream stream(InObj);
    String line;
    while (std::getline(stream, line)) {
        std::istringstream tokens(line);
        String kind;
        tokens >> kind;
        if (kind == "v") {
            Vec3 position(0.0f);
            tokens >> position.x >> position.y >> position.z;
            navMesh->m_Vertices.Add(position);
        } else if (kind == "f") {
            Polygon polygon;
            String token;
            while (tokens >> token) {
                const int32_t index = std::atoi(token.substr(0, token.find('/')).c_str());
                polygon.Vertices.Add(index < 0 ? navMesh->m_Vertices.Size() + index : index - 1);
            }
            if (polygon.Vertices.Size() >= 3) {
                navMesh->m_Polygons.Add(polygon);
            }
        } else if (kind == "#") {
            String tag;
            tokens >> tag;
            if (tag != "navmesh") {
                continue;
            }
            String setting;
            while (tokens >> setting) {
                const size_t split = setting.find('=');
                float value = 0.0f;
                if (split == String::npos || !ParseNavMeshFloat(setting.substr(split + 1), value)) {
                    continue;
                }
                const String key = setting.substr(0, split);
                if (key == "radius") {
                    navMesh->m_Agent.Radius = value;
                } else if (key == "height") {
                    navMesh->m_Agent.Height = value;
                } else if (key == "maxslope") {
                    navMesh->m_Agent.MaxSlope = value;
                } else if (key == "stepheight") {
                    navMesh->m_Agent.StepHeight = value;
                } else if (key == "voxel") {
                    navMesh->m_VoxelSize = value;
                }
            }
        }
    }

    for (const Polygon& polygon : navMesh->m_Polygons) {
        for (const int32_t index : polygon.Vertices) {
            if (index < 0 || index >= navMesh->m_Vertices.Size()) {
                AE_ERROR("NavMesh face references vertex {0}, but there are only {1}", index + 1, navMesh->m_Vertices.Size());
                return nullptr;
            }
        }
    }
    navMesh->Build();
    return navMesh;
}

String NavMesh::ToObj() const {
    String obj = "# Artifact NavMesh\n";
    obj += std::format("# navmesh radius={} height={} maxslope={} stepheight={} voxel={}\n",
                       m_Agent.Radius, m_Agent.Height, m_Agent.MaxSlope, m_Agent.StepHeight, m_VoxelSize);
    obj += "o NavMesh\n";
    for (const Vec3& vertex : m_Vertices) {
        obj += std::format("v {} {} {}\n", vertex.x, vertex.y, vertex.z);
    }
    for (const Polygon& polygon : m_Polygons) {
        obj += "f";
        for (const int32_t index : polygon.Vertices) {
            obj += std::format(" {}", index + 1);
        }
        obj += "\n";
    }
    return obj;
}

void NavMesh::Build() {
    for (Polygon& polygon : m_Polygons) {
        polygon.Center = Vec3(0.0f);
        polygon.Min = Vec3(std::numeric_limits<float>::max());
        polygon.Max = Vec3(std::numeric_limits<float>::lowest());
        for (const int32_t index : polygon.Vertices) {
            polygon.Center += m_Vertices[index];
            polygon.Min = glm::min(polygon.Min, m_Vertices[index]);
            polygon.Max = glm::max(polygon.Max, m_Vertices[index]);
        }
        polygon.Center /= (float)polygon.Vertices.Size();
        polygon.Links.Clear();
    }
    BuildLinks();
    BuildGrid();
}

void NavMesh::BuildLinks() {
    struct Edge {
        int32_t Polygon;
        Vec3 A;
        Vec3 B;
        Vec3 Direction;
        float Offset;
        float T0;
        float T1;
        bool Flipped;
    };

    constexpr float angleResolution = 1000.0f;
    constexpr float offsetResolution = 100.0f;
    auto makeKey = [](int64_t InAngle, int64_t InOffset) { return (InAngle << 32) ^ (InOffset & 0xffffffff); };

    std::vector<Edge> edges;
    std::unordered_map<int64_t, std::vector<int32_t>> lines;
    for (int32_t p = 0; p < m_Polygons.Size(); p++) {
        const Array<int32_t>& vertices = m_Polygons[p].Vertices;
        for (int32_t i = 0; i < vertices.Size(); i++) {
            const Vec3& a = m_Vertices[vertices[i]];
            const Vec3& b = m_Vertices[vertices[(i + 1) % vertices.Size()]];
            Vec3 direction(b.x - a.x, 0.0f, b.z - a.z);
            const float length = glm::length(direction);
            if (length < s_NavMeshEpsilon) {
                continue;
            }
            direction /= length;
            const bool flipped = direction.x < -s_NavMeshEpsilon || (std::abs(direction.x) <= s_NavMeshEpsilon && direction.z < 0.0f);
            if (flipped) {
                direction = -direction;
            }
            const float offset = a.z * direction.x - a.x * direction.z;
            const float t0 = a.x * direction.x + a.z * direction.z;
            const float t1 = b.x * direction.x + b.z * direction.z;
            edges.push_back({ p, a, b, direction, offset, t0, t1, flipped });

            const int64_t angleKey = std::llround(std::atan2(direction.z, direction.x) * angleResolution);
            lines[makeKey(angleKey, std::llround(offset * offsetResolution))].push_back((int32_t)edges.size() - 1);
        }
    }

    const float heightTolerance = m_Agent.StepHeight + m_VoxelSize;
    auto pointAt = [](const Edge& InEdge, float InT) {
        return glm::mix(InEdge.A, InEdge.B, (InT - InEdge.T0) / (InEdge.T1 - InEdge.T0));
    };

    for (const Edge& edge : edges) {
        const int64_t angleKey = std::llround(std::atan2(edge.Direction.z, edge.Direction.x) * angleResolution);
        const int64_t offsetKey = std::llround(edge.Offset * offsetResolution);
        for (int64_t da = -1; da <= 1; da++) {
            for (int64_t dofs = -1; dofs <= 1; dofs++) {
                const auto line = lines.find(makeKey(angleKey + da, offsetKey + dofs));
                if (line == lines.end()) {
                    continue;
                }
                for (const int32_t candidate : line->second) {
                    const Edge& other = edges[candidate];
                    if (other.Polygon == edge.Polygon || other.Flipped == edge.Flipped
                        || glm::dot(other.Direction, edge.Direction) < 0.9999f || std::abs(other.Offset - edge.Offset) > s_NavMeshLinkOverlap) {
                        continue;
                    }
                    const float low = std::max(std::min(edge.T0, edge.T1), std::min(other.T0, other.T1));
                    const float high = std::min(std::max(edge.T0, edge.T1), std::max(other.T0, other.T1));
                    if (high - low < s_NavMeshLinkOverlap) {
                        continue;
                    }
                    const Vec3 lowPoint = pointAt(edge, low);
                    const Vec3 highPoint = pointAt(edge, high);
                    if (std::abs(lowPoint.y - pointAt(other, low).y) > heightTolerance
                        || std::abs(highPoint.y - pointAt(other, high).y) > heightTolerance) {
                        continue;
                    }
                    const bool forward = edge.T0 < edge.T1;
                    m_Polygons[edge.Polygon].Links.Add({ other.Polygon, forward ? lowPoint : highPoint, forward ? highPoint : lowPoint });
                }
            }
        }
    }
}

void NavMesh::BuildGrid() {
    m_Grid.clear();
    m_GridWidth = 0;
    m_GridDepth = 0;
    if (m_Polygons.IsEmpty()) {
        return;
    }

    Vec3 min(std::numeric_limits<float>::max());
    Vec3 max(std::numeric_limits<float>::lowest());
    for (const Polygon& polygon : m_Polygons) {
        min = glm::min(min, polygon.Min);
        max = glm::max(max, polygon.Max);
    }
    m_GridOrigin = Vec2(min.x, min.z);
    m_GridCellSize = std::max(1.0f, std::max(max.x - min.x, max.z - min.z) / 64.0f);
    m_GridWidth = (int32_t)std::floor((max.x - min.x) / m_GridCellSize) + 1;
    m_GridDepth = (int32_t)std::floor((max.z - min.z) / m_GridCellSize) + 1;
    m_Grid.assign((size_t)m_GridWidth * m_GridDepth, {});

    for (int32_t p = 0; p < m_Polygons.Size(); p++) {
        const Polygon& polygon = m_Polygons[p];
        const int32_t x0 = (int32_t)std::floor((polygon.Min.x - m_GridOrigin.x) / m_GridCellSize);
        const int32_t x1 = (int32_t)std::floor((polygon.Max.x - m_GridOrigin.x) / m_GridCellSize);
        const int32_t z0 = (int32_t)std::floor((polygon.Min.z - m_GridOrigin.y) / m_GridCellSize);
        const int32_t z1 = (int32_t)std::floor((polygon.Max.z - m_GridOrigin.y) / m_GridCellSize);
        for (int32_t z = std::max(z0, 0); z <= std::min(z1, m_GridDepth - 1); z++) {
            for (int32_t x = std::max(x0, 0); x <= std::min(x1, m_GridWidth - 1); x++) {
                m_Grid[(size_t)z * m_GridWidth + x].push_back(p);
            }
        }
    }
}

Vec3 NavMesh::ClosestPointOnPolygon(int32_t InPolygon, const Vec3& InPosition) const {
    const Array<int32_t>& vertices = m_Polygons[InPolygon].Vertices;
    const int32_t count = vertices.Size();

    float sign = 0.0f;
    bool inside = true;
    for (int32_t i = 0; i < count && inside; i++) {
        const Vec3& a = m_Vertices[vertices[i]];
        const Vec3& b = m_Vertices[vertices[(i + 1) % count]];
        const float side = NavMeshCross2(b - a, InPosition - a);
        if (std::abs(side) <= s_NavMeshEpsilon) {
            continue;
        }
        if (sign == 0.0f) {
            sign = side;
        } else if ((side > 0.0f) != (sign > 0.0f)) {
            inside = false;
        }
    }

    if (inside) {
        const Vec3& origin = m_Vertices[vertices[0]];
        for (int32_t i = 1; i + 1 < count; i++) {
            const Vec3& b = m_Vertices[vertices[i]];
            const Vec3& c = m_Vertices[vertices[i + 1]];
            const float area = NavMeshCross2(b - origin, c - origin);
            if (std::abs(area) < 1e-8f) {
                continue;
            }
            const float u = NavMeshCross2(InPosition - origin, c - origin) / area;
            const float v = NavMeshCross2(b - origin, InPosition - origin) / area;
            if (u >= -s_NavMeshEpsilon && v >= -s_NavMeshEpsilon && u + v <= 1.0f + s_NavMeshEpsilon) {
                return Vec3(InPosition.x, origin.y + (b.y - origin.y) * u + (c.y - origin.y) * v, InPosition.z);
            }
        }
    }

    Vec3 closest = m_Vertices[vertices[0]];
    float closestDistance = std::numeric_limits<float>::max();
    for (int32_t i = 0; i < count; i++) {
        const Vec3& a = m_Vertices[vertices[i]];
        const Vec3& b = m_Vertices[vertices[(i + 1) % count]];
        const Vec3 edge(b.x - a.x, 0.0f, b.z - a.z);
        const float lengthSquared = glm::dot(edge, edge);
        const float t = lengthSquared > 0.0f ? glm::clamp(glm::dot(Vec3(InPosition.x - a.x, 0.0f, InPosition.z - a.z), edge) / lengthSquared, 0.0f, 1.0f) : 0.0f;
        const Vec3 point = glm::mix(a, b, t);
        const float distance = NavMeshDistanceSquared2(point, InPosition);
        if (distance < closestDistance) {
            closestDistance = distance;
            closest = point;
        }
    }
    return closest;
}

int32_t NavMesh::FindNearestPolygon(const Vec3& InPosition, const Vec3& InSearchExtents, Vec3& OutNearest) const {
    if (m_Grid.empty()) {
        return -1;
    }

    const int32_t x0 = std::max(0, (int32_t)std::floor((InPosition.x - InSearchExtents.x - m_GridOrigin.x) / m_GridCellSize));
    const int32_t x1 = std::min(m_GridWidth - 1, (int32_t)std::floor((InPosition.x + InSearchExtents.x - m_GridOrigin.x) / m_GridCellSize));
    const int32_t z0 = std::max(0, (int32_t)std::floor((InPosition.z - InSearchExtents.z - m_GridOrigin.y) / m_GridCellSize));
    const int32_t z1 = std::min(m_GridDepth - 1, (int32_t)std::floor((InPosition.z + InSearchExtents.z - m_GridOrigin.y) / m_GridCellSize));

    std::vector<int32_t> candidates;
    for (int32_t z = z0; z <= z1; z++) {
        for (int32_t x = x0; x <= x1; x++) {
            const std::vector<int32_t>& cell = m_Grid[(size_t)z * m_GridWidth + x];
            candidates.insert(candidates.end(), cell.begin(), cell.end());
        }
    }
    std::sort(candidates.begin(), candidates.end());
    candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());

    const Vec3 queryMin = InPosition - InSearchExtents;
    const Vec3 queryMax = InPosition + InSearchExtents;
    int32_t nearest = -1;
    float nearestDistance = std::numeric_limits<float>::max();
    for (const int32_t candidate : candidates) {
        const Polygon& polygon = m_Polygons[candidate];
        if (glm::any(glm::greaterThan(polygon.Min, queryMax)) || glm::any(glm::lessThan(polygon.Max, queryMin))) {
            continue;
        }
        const Vec3 point = ClosestPointOnPolygon(candidate, InPosition);
        const Vec3 offset = glm::abs(point - InPosition);
        if (glm::any(glm::greaterThan(offset, InSearchExtents))) {
            continue;
        }
        const float distance = glm::dot(point - InPosition, point - InPosition);
        if (distance < nearestDistance) {
            nearestDistance = distance;
            nearest = candidate;
            OutNearest = point;
        }
    }
    return nearest;
}

Vec3 NavMesh::ClosestPointOnPortal(const Link& InLink, const Vec3& InFrom, const Vec3& InTo) {
    const Vec3 portal = InLink.To - InLink.From;
    const Vec3 path = InTo - InFrom;
    const float denominator = NavMeshCross2(path, portal);
    float t = 0.5f;
    if (std::abs(denominator) > 1e-8f) {
        t = NavMeshCross2(InLink.From - InFrom, path) / denominator;
    } else {
        const float lengthSquared = portal.x * portal.x + portal.z * portal.z;
        t = lengthSquared > 0.0f ? ((InTo.x - InLink.From.x) * portal.x + (InTo.z - InLink.From.z) * portal.z) / lengthSquared : 0.5f;
    }
    return glm::mix(InLink.From, InLink.To, glm::clamp(t, 0.0f, 1.0f));
}

bool NavMesh::FindCorridor(int32_t InStart, int32_t InEnd, const Vec3& InFrom, const Vec3& InTo, Array<int32_t>& OutCorridor) const {
    const size_t count = (size_t)m_Polygons.Size();
    std::vector<float> cost(count, std::numeric_limits<float>::max());
    std::vector<int32_t> parent(count, -1);
    std::vector<Vec3> entry(count);
    std::vector<uint8_t> closed(count, 0);

    using OpenEntry = std::pair<float, int32_t>;
    std::priority_queue<OpenEntry, std::vector<OpenEntry>, std::greater<OpenEntry>> open;
    cost[InStart] = 0.0f;
    entry[InStart] = InFrom;
    open.push({ glm::distance(InFrom, InTo), InStart });

    int32_t best = InStart;
    float bestRemaining = std::numeric_limits<float>::max();
    while (!open.empty()) {
        const int32_t current = open.top().second;
        open.pop();
        if (closed[current]) {
            continue;
        }
        closed[current] = 1;
        if (current == InEnd) {
            best = InEnd;
            break;
        }

        const float remaining = glm::distance(ClosestPointOnPolygon(current, InTo), InTo);
        if (remaining < bestRemaining) {
            bestRemaining = remaining;
            best = current;
        }

        for (const Link& link : m_Polygons[current].Links) {
            const int32_t next = link.Polygon;
            if (closed[next]) {
                continue;
            }
            const Vec3 portal = ClosestPointOnPortal(link, entry[current], InTo);
            float nextCost = cost[current] + glm::distance(entry[current], portal);
            const float heuristic = glm::distance(portal, InTo);
            if (next == InEnd) {
                nextCost += heuristic;
            }
            if (nextCost >= cost[next]) {
                continue;
            }
            cost[next] = nextCost;
            entry[next] = portal;
            parent[next] = current;
            open.push({ next == InEnd ? nextCost : nextCost + heuristic, next });
        }
    }

    OutCorridor.Clear();
    for (int32_t polygon = best; polygon != -1; polygon = parent[polygon]) {
        OutCorridor.Add(polygon);
    }
    std::reverse(OutCorridor.GetData().begin(), OutCorridor.GetData().end());
    return best == InEnd;
}

void NavMesh::StringPull(const Vec3& InFrom, const Vec3& InTo, const Array<int32_t>& InCorridor, int32_t InMaxWaypoints, Array<Vec3>& OutWaypoints) const {
    struct Portal {
        Vec3 Left;
        Vec3 Right;
    };
    std::vector<Portal> portals;
    portals.push_back({ InFrom, InFrom });
    for (int32_t i = 0; i + 1 < InCorridor.Size(); i++) {
        const Polygon& polygon = m_Polygons[InCorridor[i]];
        for (const Link& link : polygon.Links) {
            if (link.Polygon != InCorridor[i + 1]) {
                continue;
            }
            const Vec3 direction = (link.From + link.To) * 0.5f - polygon.Center;
            const bool fromIsLeft = NavMeshCross2(direction, link.From - polygon.Center) > 0.0f;
            portals.push_back(fromIsLeft ? Portal{ link.From, link.To } : Portal{ link.To, link.From });
            break;
        }
    }
    portals.push_back({ InTo, InTo });

    auto emit = [&](const Vec3& InPoint) {
        const Vec3 last = OutWaypoints.IsEmpty() ? InFrom : OutWaypoints[OutWaypoints.Last()];
        if (NavMeshNearlyEqual(InPoint, last)) {
            return;
        }
        if (!OutWaypoints.IsEmpty()) {
            const Vec3 before = OutWaypoints.Size() > 1 ? OutWaypoints[OutWaypoints.Last() - 1] : InFrom;
            const Vec3 previous = last - before;
            const Vec3 next = InPoint - last;
            const float lengths = std::sqrt(NavMeshDistanceSquared2(last, before) * NavMeshDistanceSquared2(InPoint, last));
            if (std::abs(NavMeshCross2(previous, next)) <= 1e-3f * lengths && previous.x * next.x + previous.z * next.z > 0.0f) {
                OutWaypoints[OutWaypoints.Last()] = InPoint;
                return;
            }
        }
        OutWaypoints.Add(InPoint);
    };

    Vec3 apex = InFrom;
    Vec3 left = InFrom;
    Vec3 right = InFrom;
    int32_t apexIndex = 0;
    int32_t leftIndex = 0;
    int32_t rightIndex = 0;
    for (int32_t i = 1; i < (int32_t)portals.size() && OutWaypoints.Size() < InMaxWaypoints; i++) {
        const Vec3& portalLeft = portals[i].Left;
        const Vec3& portalRight = portals[i].Right;

        if (NavMeshCross2(right - apex, portalRight - apex) >= 0.0f) {
            if (NavMeshNearlyEqual(apex, right) || NavMeshCross2(left - apex, portalRight - apex) < 0.0f) {
                right = portalRight;
                rightIndex = i;
            } else {
                emit(left);
                apex = left;
                apexIndex = leftIndex;
                right = left = apex;
                rightIndex = leftIndex = apexIndex;
                i = apexIndex;
                continue;
            }
        }

        if (NavMeshCross2(left - apex, portalLeft - apex) <= 0.0f) {
            if (NavMeshNearlyEqual(apex, left) || NavMeshCross2(right - apex, portalLeft - apex) > 0.0f) {
                left = portalLeft;
                leftIndex = i;
            } else {
                emit(right);
                apex = right;
                apexIndex = rightIndex;
                right = left = apex;
                rightIndex = leftIndex = apexIndex;
                i = apexIndex;
                continue;
            }
        }
    }

    if (OutWaypoints.Size() < InMaxWaypoints) {
        emit(InTo);
        if (OutWaypoints.IsEmpty()) {
            OutWaypoints.Add(InTo);
        }
    }
}

bool NavMesh::FindPath(const Vec3& InFrom, const Vec3& InTo, int32_t InMaxWaypoints, Array<Vec3>& OutWaypoints) const {
    OutWaypoints.Clear();
    if (InMaxWaypoints <= 0 || IsEmpty()) {
        return false;
    }

    const Vec3 searchExtents(m_Agent.Radius + 2.0f, m_Agent.Height, m_Agent.Radius + 2.0f);
    Vec3 from;
    Vec3 to;
    const int32_t start = FindNearestPolygon(InFrom, searchExtents, from);
    const int32_t end = FindNearestPolygon(InTo, searchExtents, to);
    if (start < 0) {
        return false;
    }

    Array<int32_t> corridor;
    const bool complete = FindCorridor(start, end, from, end >= 0 ? to : InTo, corridor);
    if (!complete) {
        to = ClosestPointOnPolygon(corridor[corridor.Last()], InTo);
    }

    StringPull(from, to, corridor, InMaxWaypoints, OutWaypoints);
    return complete;
}
