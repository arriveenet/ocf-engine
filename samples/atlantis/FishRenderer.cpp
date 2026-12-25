// SPDX-License-Identifier: MIT
#include "FishRenderer.h"

#include <ocf/core/Engine.h>
#include <ocf/platform/FileSystem.h>
#include <ocf/renderer/IndexBuffer.h>
#include <ocf/renderer/Material.h>
#include <ocf/renderer/MaterialInstance.h>
#include <ocf/renderer/Renderer.h>
#include <ocf/renderer/VertexBuffer.h>
#include <ocf/rhi/Device.h>
#include <ocf/rhi/PipelineState.h>

#include <cstddef>

using namespace ocf;

FishResources::FishResources(Engine& engine)
    : m_engine(engine)
{
    m_meshes[static_cast<size_t>(FishSpecies::Shark)] = createMesh(getSharkMeshData());
    m_meshes[static_cast<size_t>(FishSpecies::Dolphin)] = createMesh(getDolphinMeshData());
    m_meshes[static_cast<size_t>(FishSpecies::Whale)] = createMesh(getWhaleMeshData());

    m_material = Material::Builder()
                     .uniformBlock(0, "FishParameters", 48)
                     .uniformMember("FishParameters", "channels0", rhi::UniformType::Float4, 0, 16)
                     .uniformMember("FishParameters", "channels1", rhi::UniformType::Float4, 16, 16)
                     .uniformMember("FishParameters", "channels2", rhi::UniformType::Float4, 32, 16)
                     .build(m_engine);

    createPipeline();
}

FishResources::~FishResources()
{
    // The device defers destruction until in-flight frames are done with the resources
    for (Mesh& mesh : m_meshes) {
        mesh.vertexBuffer->terminate(m_engine);
        delete mesh.vertexBuffer;
        mesh.indexBuffer->terminate(m_engine);
        delete mesh.indexBuffer;
    }

    m_engine.getDevice().destroyPipeline(m_pipeline);

    m_material->terminate(m_engine);
    delete m_material;
}

FishResources::Mesh FishResources::createMesh(const FishMeshData& data)
{
    using AttributeType = VertexBuffer::AttributeType;
    constexpr uint8_t stride = sizeof(FishVertex);

    Mesh mesh;
    mesh.vertexBuffer =
        VertexBuffer::Builder()
            .attribute(VertexAttribute::Position, AttributeType::Float3, stride,
                       offsetof(FishVertex, position))
            .attribute(VertexAttribute::Normal, AttributeType::Float3, stride,
                       offsetof(FishVertex, normal))
            .attribute(VertexAttribute::Custom0, AttributeType::Float4, stride,
                       offsetof(FishVertex, deform))
            .bufferCount(1)
            .vertexCount(static_cast<uint32_t>(data.vertices.size()))
            .build(m_engine);
    mesh.vertexBuffer->setBufferData(m_engine, data.vertices.data(), data.vertices.size_bytes(), 0);

    mesh.indexBuffer = IndexBuffer::Builder()
                           .indexType(IndexBuffer::IndexType::Uint)
                           .indexCount(static_cast<uint32_t>(data.indices.size()))
                           .build(m_engine);
    mesh.indexBuffer->setBufferData(m_engine, data.indices.data(), data.indices.size_bytes(), 0);
    return mesh;
}

void FishResources::createPipeline()
{
    auto& device = m_engine.getDevice();
    FileSystem* fileSystem = FileSystem::getInstance();
    const auto vertexShader = device.createShaderModule(
        rhi::ShaderStage::Vertex, fileSystem->getAssetFullPath("shaders/atlantis.vert.spv"));
    const auto fragmentShader = device.createShaderModule(
        rhi::ShaderStage::Fragment, fileSystem->getAssetFullPath("shaders/atlantis.frag.spv"));

    const Material* viewMaterial = m_engine.getRenderer().getUBOMaterial();

    // The meshes have the same vertex layout, so one pipeline draws them all
    rhi::PipelineState pipeline;
    pipeline.vertexShader = vertexShader;
    pipeline.fragmentShader = fragmentShader;
    pipeline.vertexBufferInfo =
        getMesh(FishSpecies::Shark).vertexBuffer->getVertexBufferInfoHandle();
    pipeline.pipelineLayout.setLayout[0] = viewMaterial->getDescriptorSetLayout().getHandle();
    pipeline.pipelineLayout.setLayout[1] = m_material->getDescriptorSetLayout().getHandle();
    pipeline.pipelineLayout.pushConstant = Renderer::OBJECT_PUSH_CONSTANT_RANGE;
    pipeline.rasterState.bits.depthFunc = rhi::RasterState::DepthFunc::LessEqual;
    m_pipeline = device.createPipeline(pipeline);

    device.destroyShaderModule(vertexShader);
    device.destroyShaderModule(fragmentShader);
}

FishRenderer::FishRenderer(FishResources& resources, FishSpecies species)
    : m_materialInstance(resources.m_material->createInstance())
{
    setPose(FishPose{});

    const FishResources::Mesh& mesh = resources.getMesh(species);
    m_renderables.push_back(new Renderable(mesh.vertexBuffer, mesh.indexBuffer, m_materialInstance,
                                           resources.m_pipeline));
}

FishRenderer::~FishRenderer()
{
    for (Renderable* renderable : m_renderables) {
        delete renderable;
    }
    m_renderables.clear();
}

void FishRenderer::setPose(const FishPose& pose)
{
    const auto& c = pose.channels;
    m_materialInstance->setParameter("channels0", math::vec4(c[0], c[1], c[2], c[3]));
    m_materialInstance->setParameter("channels1", math::vec4(c[4], c[5], c[6], c[7]));
    m_materialInstance->setParameter("channels2", math::vec4(c[8], c[9], c[10], c[11]));
}
