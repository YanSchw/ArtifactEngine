#include "NavMeshBuilder.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <vector>

namespace NavMeshVoxelization {

constexpr int32_t s_Unbounded = std::numeric_limits<int32_t>::max() / 2;
constexpr int32_t s_MaxRectangleSide = 256;
constexpr int32_t s_DirectionX[4] = { -1, 0, 1, 0 };
constexpr int32_t s_DirectionZ[4] = { 0, 1, 0, -1 };

struct Span {
    int32_t Min;
    int32_t Max;
    bool Walkable;
};

struct Cell {
    int32_t X;
    int32_t Z;
    int32_t Y;
    int32_t Top;
    int32_t Neighbors[4] = { -1, -1, -1, -1 };
};

struct Plane {
    float Height = 0.0f;
    float SlopeX = 0.0f;
    float SlopeZ = 0.0f;
    float CenterX = 0.0f;
    float CenterZ = 0.0f;

    float At(float InX, float InZ) const {
        return Height + SlopeX * (InX - CenterX) + SlopeZ * (InZ - CenterZ);
    }
};

class Heightfield {
public:
    Heightfield(const Vec3& InHalfExtents, const NavMeshAgentParams& InAgent, const NavMeshBuildSettings& InSettings)
        : m_Origin(-InHalfExtents), m_CellSize(std::max(InSettings.VoxelSize, 0.01f)), m_CellHeight(m_CellSize * 0.5f), m_Agent(InAgent) {
        m_Width = std::max(1, (int32_t)std::ceil(InHalfExtents.x * 2.0f / m_CellSize));
        m_Depth = std::max(1, (int32_t)std::ceil(InHalfExtents.z * 2.0f / m_CellSize));
        m_MaxHeight = std::max(1, (int32_t)std::ceil(InHalfExtents.y * 2.0f / m_CellHeight));
        m_WalkableHeight = (int32_t)std::ceil(InAgent.Height / m_CellHeight);
        m_WalkableClimb = (int32_t)std::floor(InAgent.StepHeight / m_CellHeight);
        m_RadiusCells = (int32_t)std::ceil(InAgent.Radius / m_CellSize);
        m_MinRegionCells = (int32_t)std::ceil(InSettings.MinRegionArea / (m_CellSize * m_CellSize));
        m_Columns.resize((size_t)m_Width * m_Depth);
    }

    std::shared_ptr<NavMesh> Build(const Array<Vec3>& InTriangles) {
        const float walkableNormal = std::cos(glm::radians(glm::clamp(m_Agent.MaxSlope, 0.0f, 89.9f)));
        for (int32_t i = 0; i + 2 < InTriangles.Size(); i += 3) {
            RasterizeTriangle(InTriangles[i], InTriangles[i + 1], InTriangles[i + 2], walkableNormal);
        }
        FilterLowHangingObstacles();
        FilterLedges();
        FilterLowClearance();
        BuildCells();
        Erode();
        RemoveSmallRegions();
        return Polygonize();
    }

private:
    std::vector<Span>& Column(int32_t InX, int32_t InZ) { return m_Columns[(size_t)InZ * m_Width + InX]; }
    bool InBounds(int32_t InX, int32_t InZ) const { return InX >= 0 && InZ >= 0 && InX < m_Width && InZ < m_Depth; }

    static void Divide(const std::vector<Vec3>& InPolygon, float InValue, int32_t InAxis, std::vector<Vec3>& OutBelow, std::vector<Vec3>& OutAbove) {
        OutBelow.clear();
        OutAbove.clear();
        for (size_t i = 0; i < InPolygon.size(); i++) {
            const Vec3& a = InPolygon[i];
            const Vec3& b = InPolygon[(i + 1) % InPolygon.size()];
            const float da = a[InAxis] - InValue;
            const float db = b[InAxis] - InValue;
            if (da <= 0.0f) {
                OutBelow.push_back(a);
            }
            if (da >= 0.0f) {
                OutAbove.push_back(a);
            }
            if ((da < 0.0f && db > 0.0f) || (da > 0.0f && db < 0.0f)) {
                const Vec3 crossing = a + (b - a) * (da / (da - db));
                OutBelow.push_back(crossing);
                OutAbove.push_back(crossing);
            }
        }
    }

    void RasterizeTriangle(const Vec3& InA, const Vec3& InB, const Vec3& InC, float InWalkableNormal) {
        const Vec3 normal = glm::cross(InB - InA, InC - InA);
        const float length = glm::length(normal);
        if (length < 1e-8f) {
            return;
        }
        const bool walkable = normal.y / length >= InWalkableNormal;

        const Vec3 boundsMin = m_Origin;
        const Vec3 boundsMax = m_Origin + Vec3(m_Width * m_CellSize, m_MaxHeight * m_CellHeight, m_Depth * m_CellSize);
        const Vec3 triangleMin = glm::min(InA, glm::min(InB, InC));
        const Vec3 triangleMax = glm::max(InA, glm::max(InB, InC));
        if (glm::any(glm::greaterThan(triangleMin, boundsMax)) || glm::any(glm::lessThan(triangleMax, boundsMin))) {
            return;
        }

        std::vector<Vec3> polygon = { InA, InB, InC };
        std::vector<Vec3> below;
        std::vector<Vec3> above;
        for (const int32_t axis : { 0, 2 }) {
            Divide(polygon, boundsMin[axis], axis, below, above);
            Divide(above, boundsMax[axis], axis, polygon, below);
            if (polygon.size() < 3) {
                return;
            }
        }

        std::vector<Vec3> row;
        std::vector<Vec3> rest;
        std::vector<Vec3> cell;
        std::vector<Vec3> rowRest;
        const int32_t z0 = glm::clamp((int32_t)std::floor((triangleMin.z - m_Origin.z) / m_CellSize), 0, m_Depth - 1);
        const int32_t z1 = glm::clamp((int32_t)std::floor((triangleMax.z - m_Origin.z) / m_CellSize), 0, m_Depth - 1);
        for (int32_t z = z0; z <= z1; z++) {
            Divide(polygon, m_Origin.z + (z + 1) * m_CellSize, 2, row, rest);
            polygon.swap(rest);
            if (row.size() < 3) {
                continue;
            }

            float rowMin = row[0].x;
            float rowMax = row[0].x;
            for (const Vec3& point : row) {
                rowMin = std::min(rowMin, point.x);
                rowMax = std::max(rowMax, point.x);
            }
            const int32_t x0 = glm::clamp((int32_t)std::floor((rowMin - m_Origin.x) / m_CellSize), 0, m_Width - 1);
            const int32_t x1 = glm::clamp((int32_t)std::floor((rowMax - m_Origin.x) / m_CellSize), 0, m_Width - 1);
            for (int32_t x = x0; x <= x1; x++) {
                Divide(row, m_Origin.x + (x + 1) * m_CellSize, 0, cell, rowRest);
                row.swap(rowRest);
                if (cell.size() < 3) {
                    continue;
                }

                float low = cell[0].y;
                float high = cell[0].y;
                for (const Vec3& point : cell) {
                    low = std::min(low, point.y);
                    high = std::max(high, point.y);
                }
                low -= m_Origin.y;
                high -= m_Origin.y;
                if (high < 0.0f || low > m_MaxHeight * m_CellHeight) {
                    continue;
                }
                const int32_t spanMin = glm::clamp((int32_t)std::floor(low / m_CellHeight), 0, m_MaxHeight);
                const int32_t spanMax = glm::clamp((int32_t)std::ceil(high / m_CellHeight), spanMin + 1, m_MaxHeight);
                AddSpan(Column(x, z), { spanMin, spanMax, walkable });
            }
        }
    }

    void AddSpan(std::vector<Span>& OutColumn, Span InSpan) const {
        size_t i = 0;
        while (i < OutColumn.size()) {
            const Span& current = OutColumn[i];
            if (current.Min > InSpan.Max) {
                break;
            }
            if (current.Max < InSpan.Min) {
                i++;
                continue;
            }
            if (std::abs(current.Max - InSpan.Max) <= m_WalkableClimb) {
                InSpan.Walkable = InSpan.Walkable || current.Walkable;
            } else if (current.Max > InSpan.Max) {
                InSpan.Walkable = current.Walkable;
            }
            InSpan.Min = std::min(InSpan.Min, current.Min);
            InSpan.Max = std::max(InSpan.Max, current.Max);
            OutColumn.erase(OutColumn.begin() + (std::ptrdiff_t)i);
        }
        OutColumn.insert(OutColumn.begin() + (std::ptrdiff_t)i, InSpan);
    }

    static int32_t SpanTop(const std::vector<Span>& InColumn, size_t InIndex) {
        return InIndex + 1 < InColumn.size() ? InColumn[InIndex + 1].Min : s_Unbounded;
    }

    void FilterLowHangingObstacles() {
        for (std::vector<Span>& column : m_Columns) {
            bool previousWalkable = false;
            int32_t previousMax = 0;
            for (Span& span : column) {
                const bool walkable = span.Walkable;
                if (!span.Walkable && previousWalkable && span.Max - previousMax <= m_WalkableClimb) {
                    span.Walkable = true;
                }
                previousWalkable = walkable;
                previousMax = span.Max;
            }
        }
    }

    void FilterLedges() {
        for (int32_t z = 0; z < m_Depth; z++) {
            for (int32_t x = 0; x < m_Width; x++) {
                std::vector<Span>& column = Column(x, z);
                for (size_t s = 0; s < column.size(); s++) {
                    if (!column[s].Walkable) {
                        continue;
                    }
                    const int32_t bottom = column[s].Max;
                    const int32_t top = SpanTop(column, s);
                    int32_t lowestDrop = s_Unbounded;
                    int32_t accessibleMin = bottom;
                    int32_t accessibleMax = bottom;
                    for (int32_t direction = 0; direction < 4; direction++) {
                        const int32_t nx = x + s_DirectionX[direction];
                        const int32_t nz = z + s_DirectionZ[direction];
                        if (!InBounds(nx, nz)) {
                            continue;
                        }
                        const std::vector<Span>& neighbor = Column(nx, nz);
                        const int32_t firstTop = neighbor.empty() ? s_Unbounded : neighbor[0].Min;
                        if (std::min(top, firstTop) - std::max(bottom, -m_WalkableClimb) > m_WalkableHeight) {
                            lowestDrop = std::min(lowestDrop, -m_WalkableClimb - bottom);
                        }
                        for (size_t n = 0; n < neighbor.size(); n++) {
                            const int32_t neighborBottom = neighbor[n].Max;
                            const int32_t neighborTop = SpanTop(neighbor, n);
                            if (std::min(top, neighborTop) - std::max(bottom, neighborBottom) <= m_WalkableHeight) {
                                continue;
                            }
                            lowestDrop = std::min(lowestDrop, neighborBottom - bottom);
                            if (std::abs(neighborBottom - bottom) <= m_WalkableClimb) {
                                accessibleMin = std::min(accessibleMin, neighborBottom);
                                accessibleMax = std::max(accessibleMax, neighborBottom);
                            }
                        }
                    }
                    if (lowestDrop < -m_WalkableClimb || accessibleMax - accessibleMin > m_WalkableClimb) {
                        column[s].Walkable = false;
                    }
                }
            }
        }
    }

    void FilterLowClearance() {
        for (std::vector<Span>& column : m_Columns) {
            for (size_t s = 0; s < column.size(); s++) {
                if (SpanTop(column, s) - column[s].Max < m_WalkableHeight) {
                    column[s].Walkable = false;
                }
            }
        }
    }

    void BuildCells() {
        m_ColumnStart.assign(m_Columns.size() + 1, 0);
        for (int32_t z = 0; z < m_Depth; z++) {
            for (int32_t x = 0; x < m_Width; x++) {
                const std::vector<Span>& column = Column(x, z);
                m_ColumnStart[(size_t)z * m_Width + x] = (int32_t)m_Cells.size();
                for (size_t s = 0; s < column.size(); s++) {
                    if (column[s].Walkable) {
                        m_Cells.push_back({ x, z, column[s].Max, SpanTop(column, s) });
                    }
                }
            }
        }
        m_ColumnStart.back() = (int32_t)m_Cells.size();

        for (Cell& cell : m_Cells) {
            for (int32_t direction = 0; direction < 4; direction++) {
                const int32_t nx = cell.X + s_DirectionX[direction];
                const int32_t nz = cell.Z + s_DirectionZ[direction];
                if (!InBounds(nx, nz)) {
                    continue;
                }
                const size_t column = (size_t)nz * m_Width + nx;
                int32_t closest = s_Unbounded;
                for (int32_t n = m_ColumnStart[column]; n < m_ColumnStart[column + 1]; n++) {
                    const Cell& neighbor = m_Cells[n];
                    const int32_t step = std::abs(neighbor.Y - cell.Y);
                    if (step <= m_WalkableClimb && std::min(cell.Top, neighbor.Top) - std::max(cell.Y, neighbor.Y) >= m_WalkableHeight && step < closest) {
                        closest = step;
                        cell.Neighbors[direction] = n;
                    }
                }
            }
        }
        m_Removed.assign(m_Cells.size(), 0);
    }

    void RemoveCells(const std::vector<uint8_t>& InRemove) {
        for (size_t c = 0; c < m_Cells.size(); c++) {
            m_Removed[c] = m_Removed[c] || InRemove[c];
        }
        for (Cell& cell : m_Cells) {
            for (int32_t& neighbor : cell.Neighbors) {
                if (neighbor >= 0 && m_Removed[neighbor]) {
                    neighbor = -1;
                }
            }
        }
    }

    void Erode() {
        if (m_RadiusCells <= 0) {
            return;
        }
        const int32_t count = (int32_t)m_Cells.size();
        std::vector<int32_t> distance(count, s_Unbounded);
        for (int32_t c = 0; c < count; c++) {
            int32_t connected = 0;
            for (int32_t direction = 0; direction < 4; direction++) {
                const bool outside = !InBounds(m_Cells[c].X + s_DirectionX[direction], m_Cells[c].Z + s_DirectionZ[direction]);
                connected += outside || m_Cells[c].Neighbors[direction] >= 0;
            }
            if (connected != 4) {
                distance[c] = 0;
            }
        }

        auto relax = [&](int32_t InCell, int32_t InDirection, int32_t InDiagonal) {
            const int32_t straight = m_Cells[InCell].Neighbors[InDirection];
            if (straight < 0) {
                return;
            }
            distance[InCell] = std::min(distance[InCell], distance[straight] + 2);
            const int32_t diagonal = m_Cells[straight].Neighbors[InDiagonal];
            if (diagonal >= 0) {
                distance[InCell] = std::min(distance[InCell], distance[diagonal] + 3);
            }
        };
        for (int32_t c = 0; c < count; c++) {
            relax(c, 0, 3);
            relax(c, 3, 2);
        }
        for (int32_t c = count - 1; c >= 0; c--) {
            relax(c, 2, 1);
            relax(c, 1, 0);
        }

        std::vector<uint8_t> remove(count, 0);
        for (int32_t c = 0; c < count; c++) {
            remove[c] = distance[c] < m_RadiusCells * 2;
        }
        RemoveCells(remove);
    }

    void RemoveSmallRegions() {
        const int32_t count = (int32_t)m_Cells.size();
        std::vector<uint8_t> visited(m_Removed);
        std::vector<uint8_t> remove(count, 0);
        std::vector<int32_t> region;
        for (int32_t seed = 0; seed < count; seed++) {
            if (visited[seed]) {
                continue;
            }
            region.clear();
            region.push_back(seed);
            visited[seed] = 1;
            for (size_t i = 0; i < region.size(); i++) {
                for (const int32_t neighbor : m_Cells[region[i]].Neighbors) {
                    if (neighbor >= 0 && !visited[neighbor]) {
                        visited[neighbor] = 1;
                        region.push_back(neighbor);
                    }
                }
            }
            if ((int32_t)region.size() < m_MinRegionCells) {
                for (const int32_t cell : region) {
                    remove[cell] = 1;
                }
            }
        }
        RemoveCells(remove);
    }

    float CellCenterX(const Cell& InCell) const { return m_Origin.x + (InCell.X + 0.5f) * m_CellSize; }
    float CellCenterZ(const Cell& InCell) const { return m_Origin.z + (InCell.Z + 0.5f) * m_CellSize; }
    float CellFloor(const Cell& InCell) const { return m_Origin.y + InCell.Y * m_CellHeight; }

    Plane FitPlane(const std::vector<int32_t>& InCells) const {
        Plane plane;
        for (const int32_t c : InCells) {
            plane.CenterX += CellCenterX(m_Cells[c]);
            plane.CenterZ += CellCenterZ(m_Cells[c]);
            plane.Height += CellFloor(m_Cells[c]);
        }
        const float count = (float)InCells.size();
        plane.CenterX /= count;
        plane.CenterZ /= count;
        plane.Height /= count;

        float xx = 0.0f, zz = 0.0f, xz = 0.0f, xy = 0.0f, zy = 0.0f;
        for (const int32_t c : InCells) {
            const float dx = CellCenterX(m_Cells[c]) - plane.CenterX;
            const float dz = CellCenterZ(m_Cells[c]) - plane.CenterZ;
            const float dy = CellFloor(m_Cells[c]) - plane.Height;
            xx += dx * dx;
            zz += dz * dz;
            xz += dx * dz;
            xy += dx * dy;
            zy += dz * dy;
        }
        const float determinant = xx * zz - xz * xz;
        if (std::abs(determinant) > 1e-8f) {
            plane.SlopeX = (xy * zz - zy * xz) / determinant;
            plane.SlopeZ = (zy * xx - xy * xz) / determinant;
        } else if (xx > 1e-8f) {
            plane.SlopeX = xy / xx;
        } else if (zz > 1e-8f) {
            plane.SlopeZ = zy / zz;
        }
        return plane;
    }

    bool IsPlanar(const std::vector<int32_t>& InCells) const {
        const Plane plane = FitPlane(InCells);
        const float tolerance = m_CellHeight * 1.5f;
        for (const int32_t c : InCells) {
            if (std::abs(plane.At(CellCenterX(m_Cells[c]), CellCenterZ(m_Cells[c])) - CellFloor(m_Cells[c])) > tolerance) {
                return false;
            }
        }
        return true;
    }

    struct Rectangle {
        std::vector<int32_t> Cells;
        int32_t Width = 1;
        int32_t Depth = 1;
    };

    Rectangle GrowRectangle(int32_t InStart, const std::vector<uint8_t>& InAssigned, int32_t InAlong, int32_t InAcross) const {
        std::vector<int32_t> cells = { InStart };
        int32_t length = 1;
        while (length < s_MaxRectangleSide) {
            const int32_t next = m_Cells[cells.back()].Neighbors[InAlong];
            if (next < 0 || InAssigned[next]) {
                break;
            }
            cells.push_back(next);
            if (!IsPlanar(cells)) {
                cells.pop_back();
                break;
            }
            length++;
        }

        int32_t lines = 1;
        std::vector<int32_t> line;
        while (lines < s_MaxRectangleSide) {
            line.clear();
            const size_t previousLine = cells.size() - (size_t)length;
            for (int32_t i = 0; i < length; i++) {
                const int32_t next = m_Cells[cells[previousLine + i]].Neighbors[InAcross];
                if (next < 0 || InAssigned[next] || (i > 0 && m_Cells[line.back()].Neighbors[InAlong] != next)) {
                    break;
                }
                line.push_back(next);
            }
            if ((int32_t)line.size() != length) {
                break;
            }
            cells.insert(cells.end(), line.begin(), line.end());
            if (!IsPlanar(cells)) {
                cells.resize(cells.size() - line.size());
                break;
            }
            lines++;
        }

        const bool alongX = InAlong == 2;
        return { std::move(cells), alongX ? length : lines, alongX ? lines : length };
    }

    std::shared_ptr<NavMesh> Polygonize() {
        Array<Vec3> vertices;
        Array<Array<int32_t>> polygons;
        std::unordered_map<int64_t, int32_t> welded;
        auto addVertex = [&](int32_t InX, int32_t InZ, float InY) {
            const int64_t height = std::llround(InY / (m_CellHeight * 0.25f));
            const int64_t key = ((int64_t)InX << 42) ^ ((int64_t)InZ << 21) ^ (height & 0x1fffff);
            const auto found = welded.find(key);
            if (found != welded.end()) {
                return found->second;
            }
            vertices.Add(Vec3(m_Origin.x + InX * m_CellSize, InY, m_Origin.z + InZ * m_CellSize));
            welded[key] = vertices.Size() - 1;
            return vertices.Size() - 1;
        };

        std::vector<uint8_t> assigned(m_Removed);
        for (int32_t start = 0; start < (int32_t)m_Cells.size(); start++) {
            if (assigned[start]) {
                continue;
            }

            Rectangle rectangle = GrowRectangle(start, assigned, 2, 1);
            Rectangle alongZ = GrowRectangle(start, assigned, 1, 2);
            if (alongZ.Cells.size() > rectangle.Cells.size()) {
                rectangle = std::move(alongZ);
            }
            for (const int32_t c : rectangle.Cells) {
                assigned[c] = 1;
            }

            const Plane plane = FitPlane(rectangle.Cells);
            const int32_t x0 = m_Cells[start].X;
            const int32_t z0 = m_Cells[start].Z;
            const int32_t x1 = x0 + rectangle.Width;
            const int32_t z1 = z0 + rectangle.Depth;
            auto corner = [&](int32_t InX, int32_t InZ) {
                return addVertex(InX, InZ, plane.At(m_Origin.x + InX * m_CellSize, m_Origin.z + InZ * m_CellSize));
            };
            polygons.Add({ corner(x0, z0), corner(x0, z1), corner(x1, z1), corner(x1, z0) });
        }

        NavMeshAgentParams agent = m_Agent;
        return std::make_shared<NavMesh>(agent, m_CellSize, std::move(vertices), polygons);
    }

    Vec3 m_Origin;
    float m_CellSize;
    float m_CellHeight;
    NavMeshAgentParams m_Agent;
    int32_t m_Width = 0;
    int32_t m_Depth = 0;
    int32_t m_MaxHeight = 0;
    int32_t m_WalkableHeight = 0;
    int32_t m_WalkableClimb = 0;
    int32_t m_RadiusCells = 0;
    int32_t m_MinRegionCells = 0;
    std::vector<std::vector<Span>> m_Columns;
    std::vector<Cell> m_Cells;
    std::vector<int32_t> m_ColumnStart;
    std::vector<uint8_t> m_Removed;
};

}

std::shared_ptr<NavMesh> NavMeshBuilder::Build(const Array<Vec3>& InTriangles, const Vec3& InHalfExtents,
                                               const NavMeshAgentParams& InAgent, const NavMeshBuildSettings& InSettings) {
    return NavMeshVoxelization::Heightfield(InHalfExtents, InAgent, InSettings).Build(InTriangles);
}
