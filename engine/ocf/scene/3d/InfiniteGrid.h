// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/core/compiler.h"
#include "ocf/math/vec4.h"
#include "ocf/rhi/Handle.h"
#include "ocf/scene/Component.h"

namespace ocf {

class Engine;
class IndexBuffer;
class Material;
class MaterialInstance;
class VertexBuffer;

/** @brief The look of an InfiniteGrid. Colors are linear, with straight alpha. */
struct InfiniteGridParams {
    float cellSize = 1.0f;
    float majorInterval = 10.0f; ///< Every n-th line is a major line (at least 2)
    float lineWidth = 1.0f;      ///< In pixels, at any distance
    float fadeDistance = 80.0f;  ///< Where the grid ends. Keep it below the far plane of the camera

    math::vec4 color = math::vec4(0.35f, 0.35f, 0.35f, 0.4f);
    math::vec4 majorColor = math::vec4(0.35f, 0.35f, 0.35f, 0.9f);
    math::vec4 axisColorX = math::vec4(0.8f, 0.05f, 0.05f, 1.0f); ///< The line on the X axis
    math::vec4 axisColorZ = math::vec4(0.05f, 0.15f, 0.8f, 1.0f); ///< The line on the Z axis
};

/**
 * @brief Draws an anti-aliased grid without an edge on the XZ plane of its node, as in an editor.
 *
 * The lines are computed in the fragment shader on a quad that follows the camera, and fade out
 * with the distance. As the camera moves away from the plane, the cells merge into cells
 * majorInterval times as large, so that the grid stays readable.
 *
 * The grid is blended and does not write depth: opaque objects hide it, and it does not hide
 * anything. A surface on the same plane would flicker with it, so put that slightly lower.
 *
 * For a grid with fixed bounds, see PrimitiveMesh::createGrid().
 */
class OCF_API InfiniteGrid : public Component {
public:
    explicit InfiniteGrid(Engine& engine, const InfiniteGridParams& params = {});
    ~InfiniteGrid() override;

    InfiniteGrid(const InfiniteGrid&) = delete;
    InfiniteGrid& operator=(const InfiniteGrid&) = delete;

    /** @brief Changes the look. Values out of range are clamped. */
    void setParams(const InfiniteGridParams& params);
    const InfiniteGridParams& getParams() const noexcept { return m_params; }

private:
    void createQuad();
    void createPipeline();

    Engine& m_engine;
    InfiniteGridParams m_params;
    rhi::ShaderModuleHandle m_vertexShader;
    rhi::ShaderModuleHandle m_fragmentShader;
    rhi::PipelineHandle m_pipeline;
    Material* m_material = nullptr;
    MaterialInstance* m_materialInstance = nullptr;
    VertexBuffer* m_vertexBuffer = nullptr;
    IndexBuffer* m_indexBuffer = nullptr;
};

} // namespace ocf
