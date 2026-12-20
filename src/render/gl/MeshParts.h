// A mesh cut into parts that 16-bit indices can draw: OpenGL ES 2.0 has no 32-bit indices, so a part has at most
// 65,536 vertices (.claude/docs/render-gl.md "Buffers and meshes"). No GL here: the parts are made on the CPU.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::gl
{

inline constexpr uint32_t kMaxPartVertices = 65536;
// An entry of the vertex map not used by the part being made.
inline constexpr uint32_t kNoPartVertex = 0xFFFFFFFF;

struct MeshPart
{
    size_t firstTriangle = 0; // the part's triangles: the mesh's from this one on, in their order
    size_t triangleCount = 0;
    size_t vertexCount = 0; // the part's vertices
};

// The next part of a mesh of triangles (`indices`, three a triangle, into the mesh's vertices) from triangle `first`:
// as many triangles in their order as have at most `limit` vertices together (1 to kMaxPartVertices; three at
// least). `partVertices` gets the mesh's index of each of the part's vertices, in the order of their first use, and
// `partIndices` the triangles' 16-bit indices into them; each needs room for the part (`limit` vertices, the rest of
// the triangles' indices or as many as fit: a part ends where it is full). `vertexMap` has an entry for each of
// the mesh's vertices, all kNoPartVertex, and is left so. The triangles' order is kept across the parts (their
// order of drawing). A part of no triangles: the mesh's end, or no room.
MeshPart nextMeshPart(std::span<const uint32_t> indices, size_t first, std::span<uint32_t> vertexMap,
                      std::span<uint32_t> partVertices, std::span<uint16_t> partIndices,
                      uint32_t limit = kMaxPartVertices);

} // namespace reborn::render::gl
