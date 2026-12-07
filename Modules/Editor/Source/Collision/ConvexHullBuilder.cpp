#include "ConvexHullBuilder.h"
#include <unordered_map>

namespace ConvexHullBuilder {

    struct HullFace {
        uint32_t Vertices[3] = { 0, 0, 0 };
        Vec3 Normal = Vec3(0.0f);
        float Offset = 0.0f;
        Array<uint32_t> Outside;
        bool Alive = true;

        float Distance(const Vec3& InPoint) const { return glm::dot(Normal, InPoint) - Offset; }
    };

    static uint64_t EdgeKey(uint32_t InFrom, uint32_t InTo) {
        return ((uint64_t)InFrom << 32) | InTo;
    }

    class QuickHull {
    public:
        QuickHull(const Array<Vec3>& InPoints) : m_Points(InPoints) {
            Vec3 extent(0.0f);
            for (const Vec3& point : InPoints) {
                extent = glm::max(extent, glm::abs(point));
            }
            m_Epsilon = 1.0e-5f * (extent.x + extent.y + extent.z);
        }

        bool Run(int32_t InMaxVertices) {
            if (!BuildSimplex()) {
                return false;
            }
            for (int32_t vertexCount = 4; vertexCount < InMaxVertices; vertexCount++) {
                int32_t face = -1;
                uint32_t eye = 0;
                if (!FindFarthestOutsidePoint(face, eye)) {
                    break;
                }
                AddPoint((uint32_t)face, eye);
            }
            return true;
        }

        void Extract(ConvexCollider& OutHull) const {
            OutHull.Vertices.Clear();
            OutHull.Indices.Clear();
            std::unordered_map<uint32_t, uint32_t> remap;
            for (const HullFace& face : m_Faces) {
                if (!face.Alive) {
                    continue;
                }
                for (uint32_t vertex : face.Vertices) {
                    auto [it, inserted] = remap.try_emplace(vertex, (uint32_t)OutHull.Vertices.Size());
                    if (inserted) {
                        OutHull.Vertices.Add(m_Points[vertex]);
                    }
                    OutHull.Indices.Add(it->second);
                }
            }
        }

    private:
        bool BuildSimplex() {
            uint32_t extremes[6] = { 0, 0, 0, 0, 0, 0 };
            for (uint32_t i = 0; i < (uint32_t)m_Points.Size(); i++) {
                for (int32_t axis = 0; axis < 3; axis++) {
                    if (m_Points[i][axis] < m_Points[extremes[axis * 2]][axis]) extremes[axis * 2] = i;
                    if (m_Points[i][axis] > m_Points[extremes[axis * 2 + 1]][axis]) extremes[axis * 2 + 1] = i;
                }
            }

            uint32_t a = 0, b = 0;
            float widest = -1.0f;
            for (int32_t axis = 0; axis < 3; axis++) {
                const float distance = glm::distance(m_Points[extremes[axis * 2]], m_Points[extremes[axis * 2 + 1]]);
                if (distance > widest) {
                    widest = distance;
                    a = extremes[axis * 2];
                    b = extremes[axis * 2 + 1];
                }
            }
            if (widest <= m_Epsilon) {
                return false;
            }

            const Vec3 direction = glm::normalize(m_Points[b] - m_Points[a]);
            uint32_t c = 0;
            float farthest = 0.0f;
            for (uint32_t i = 0; i < (uint32_t)m_Points.Size(); i++) {
                const float distance = glm::length(glm::cross(m_Points[i] - m_Points[a], direction));
                if (distance > farthest) {
                    farthest = distance;
                    c = i;
                }
            }
            if (farthest <= m_Epsilon) {
                return false;
            }

            const Vec3 normal = glm::normalize(glm::cross(m_Points[b] - m_Points[a], m_Points[c] - m_Points[a]));
            uint32_t d = 0;
            farthest = 0.0f;
            for (uint32_t i = 0; i < (uint32_t)m_Points.Size(); i++) {
                const float distance = glm::abs(glm::dot(m_Points[i] - m_Points[a], normal));
                if (distance > farthest) {
                    farthest = distance;
                    d = i;
                }
            }
            if (farthest <= m_Epsilon) {
                return false;
            }

            if (glm::dot(m_Points[d] - m_Points[a], normal) > 0.0f) {
                std::swap(b, c);
            }
            AddFace(a, b, c);
            AddFace(a, d, b);
            AddFace(b, d, c);
            AddFace(c, d, a);

            Array<uint32_t> points;
            for (uint32_t i = 0; i < (uint32_t)m_Points.Size(); i++) {
                if (i != a && i != b && i != c && i != d) {
                    points.Add(i);
                }
            }
            AssignOutside(points, 0);
            return true;
        }

        uint32_t AddFace(uint32_t InA, uint32_t InB, uint32_t InC) {
            HullFace face;
            face.Vertices[0] = InA;
            face.Vertices[1] = InB;
            face.Vertices[2] = InC;
            const Vec3 normal = glm::cross(m_Points[InB] - m_Points[InA], m_Points[InC] - m_Points[InA]);
            const float length = glm::length(normal);
            face.Normal = length > 0.0f ? normal / length : Vec3(0.0f);
            face.Offset = glm::dot(face.Normal, m_Points[InA]);

            const uint32_t index = (uint32_t)m_Faces.Size();
            m_Faces.Add(std::move(face));
            m_EdgeFaces[EdgeKey(InA, InB)] = index;
            m_EdgeFaces[EdgeKey(InB, InC)] = index;
            m_EdgeFaces[EdgeKey(InC, InA)] = index;
            return index;
        }

        void AssignOutside(const Array<uint32_t>& InPoints, uint32_t InFirstFace) {
            for (uint32_t point : InPoints) {
                int32_t best = -1;
                float bestDistance = m_Epsilon;
                for (uint32_t i = InFirstFace; i < (uint32_t)m_Faces.Size(); i++) {
                    const float distance = m_Faces[i].Distance(m_Points[point]);
                    if (m_Faces[i].Alive && distance > bestDistance) {
                        bestDistance = distance;
                        best = (int32_t)i;
                    }
                }
                if (best >= 0) {
                    m_Faces[best].Outside.Add(point);
                }
            }
        }

        bool FindFarthestOutsidePoint(int32_t& OutFace, uint32_t& OutPoint) const {
            float farthest = m_Epsilon;
            for (int32_t i = 0; i < m_Faces.Size(); i++) {
                if (!m_Faces[i].Alive) {
                    continue;
                }
                for (uint32_t point : m_Faces[i].Outside) {
                    const float distance = m_Faces[i].Distance(m_Points[point]);
                    if (distance > farthest) {
                        farthest = distance;
                        OutFace = i;
                        OutPoint = point;
                    }
                }
            }
            return OutFace >= 0;
        }

        void AddPoint(uint32_t InFace, uint32_t InEye) {
            const Vec3& eye = m_Points[InEye];

            Array<uint32_t> visible = { InFace };
            Array<uint8_t> isVisible;
            isVisible.Resize(m_Faces.Size());
            isVisible[InFace] = 1;
            for (int32_t i = 0; i < visible.Size(); i++) {
                const HullFace& face = m_Faces[visible[i]];
                for (int32_t edge = 0; edge < 3; edge++) {
                    const uint32_t neighbor = m_EdgeFaces[EdgeKey(face.Vertices[(edge + 1) % 3], face.Vertices[edge])];
                    if (!isVisible[neighbor] && m_Faces[neighbor].Distance(eye) > m_Epsilon) {
                        isVisible[neighbor] = 1;
                        visible.Add(neighbor);
                    }
                }
            }

            Array<std::pair<uint32_t, uint32_t>> horizon;
            Array<uint32_t> orphans;
            for (uint32_t index : visible) {
                const HullFace& face = m_Faces[index];
                for (int32_t edge = 0; edge < 3; edge++) {
                    const uint32_t from = face.Vertices[edge];
                    const uint32_t to = face.Vertices[(edge + 1) % 3];
                    if (!isVisible[m_EdgeFaces[EdgeKey(to, from)]]) {
                        horizon.Add({ from, to });
                    }
                }
                for (uint32_t point : face.Outside) {
                    if (point != InEye) {
                        orphans.Add(point);
                    }
                }
            }

            for (uint32_t index : visible) {
                HullFace& face = m_Faces[index];
                face.Alive = false;
                face.Outside.Clear();
                for (int32_t edge = 0; edge < 3; edge++) {
                    const uint64_t key = EdgeKey(face.Vertices[edge], face.Vertices[(edge + 1) % 3]);
                    auto it = m_EdgeFaces.find(key);
                    if (it != m_EdgeFaces.end() && it->second == index) {
                        m_EdgeFaces.erase(it);
                    }
                }
            }

            const uint32_t firstNewFace = (uint32_t)m_Faces.Size();
            for (const auto& [from, to] : horizon) {
                AddFace(from, to, InEye);
            }
            AssignOutside(orphans, firstNewFace);
        }

        const Array<Vec3>& m_Points;
        Array<HullFace> m_Faces;
        std::unordered_map<uint64_t, uint32_t> m_EdgeFaces;
        float m_Epsilon = 0.0f;
    };

    bool Build(const Array<Vec3>& InPoints, int32_t InMaxVertices, ConvexCollider& OutHull) {
        if (InPoints.Size() < 4) {
            return false;
        }
        QuickHull hull(InPoints);
        if (!hull.Run(glm::max(InMaxVertices, 4))) {
            return false;
        }
        hull.Extract(OutHull);
        return true;
    }

    float ComputeVolume(const ConvexCollider& InHull) {
        Vec3 center(0.0f);
        for (const Vec3& vertex : InHull.Vertices) {
            center += vertex;
        }
        center /= (float)glm::max(InHull.Vertices.Size(), 1);

        float volume = 0.0f;
        for (int32_t i = 0; i + 2 < InHull.Indices.Size(); i += 3) {
            const Vec3 a = InHull.Vertices[InHull.Indices[i]] - center;
            const Vec3 b = InHull.Vertices[InHull.Indices[i + 1]] - center;
            const Vec3 c = InHull.Vertices[InHull.Indices[i + 2]] - center;
            volume += glm::dot(a, glm::cross(b, c));
        }
        return volume / 6.0f;
    }

}
