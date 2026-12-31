#include "render/gl/MeshParts.h"

namespace reborn::render::gl
{

MeshPart nextMeshPart(std::span<const uint32_t> indices, size_t first, std::span<uint32_t> vertexMap,
                      std::span<uint32_t> partVertices, std::span<uint16_t> partIndices, uint32_t limit)
{
    MeshPart part;

    part.firstTriangle = first;

    if (limit > kMaxPartVertices)
    {
        limit = kMaxPartVertices;
    }

    if (limit > partVertices.size())
    {
        limit = static_cast<uint32_t>(partVertices.size());
    }

    const size_t triangles = indices.size() / 3;

    for (size_t t = first; t < triangles; ++t)
    {
        if (partIndices.size() < (part.triangleCount + 1) * 3)
        {
            break;
        }

        // The triangle's vertices not in the part yet (a vertex twice in it counted once).
        const uint32_t* corner = indices.data() + t * 3;
        size_t added = 0;

        for (size_t c = 0; c < 3; ++c)
        {
            const bool repeated = (c >= 1 && corner[c] == corner[0]) || (c == 2 && corner[2] == corner[1]);

            if (vertexMap[corner[c]] == kNoPartVertex && !repeated)
            {
                ++added;
            }
        }

        if (part.vertexCount + added > limit)
        {
            break;
        }

        for (size_t c = 0; c < 3; ++c)
        {
            uint32_t& local = vertexMap[corner[c]];

            if (local == kNoPartVertex)
            {
                local = static_cast<uint32_t>(part.vertexCount);
                partVertices[part.vertexCount++] = corner[c];
            }

            partIndices[part.triangleCount * 3 + c] = static_cast<uint16_t>(local);
        }

        ++part.triangleCount;
    }

    // The map left as it was given.
    for (size_t v = 0; v < part.vertexCount; ++v)
    {
        vertexMap[partVertices[v]] = kNoPartVertex;
    }

    return part;
}

} // namespace reborn::render::gl
