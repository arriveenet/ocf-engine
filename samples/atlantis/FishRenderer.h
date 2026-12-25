// SPDX-License-Identifier: MIT
#pragma once

#include "FishMeshData.h"
#include "FishSimulation.h"

#include <ocf/rhi/Handle.h>
#include <ocf/scene/Component.h>

#include <array>

namespace ocf {
class Engine;
class IndexBuffer;
class Material;
class MaterialInstance;
class VertexBuffer;
} // namespace ocf

/** @brief The GPU resources shared by all fish: a mesh per species, the material, the pipeline. */
class FishResources {
public:
    explicit FishResources(ocf::Engine& engine);
    ~FishResources();

    FishResources(const FishResources&) = delete;
    FishResources& operator=(const FishResources&) = delete;

private:
    friend class FishRenderer;

    struct Mesh {
        ocf::VertexBuffer* vertexBuffer = nullptr;
        ocf::IndexBuffer* indexBuffer = nullptr;
    };

    Mesh createMesh(const FishMeshData& data);
    void createPipeline();

    const Mesh& getMesh(FishSpecies species) const
    {
        return m_meshes[static_cast<size_t>(species)];
    }

    ocf::Engine& m_engine;
    std::array<Mesh, 3> m_meshes; // Indexed by FishSpecies
    ocf::Material* m_material = nullptr;
    ocf::rhi::PipelineHandle m_pipeline;
};

/** @brief Draws one fish. The body is bent in the vertex shader. */
class FishRenderer : public ocf::Component {
public:
    /** resources must outlive the drawing of this component. */
    FishRenderer(FishResources& resources, FishSpecies species);
    ~FishRenderer() override;

    void setPose(const FishPose& pose);

private:
    ocf::MaterialInstance* m_materialInstance = nullptr; // Owned by the material
};
