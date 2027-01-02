// SPDX-License-Identifier: MIT
#include "ocf/scene/3d/InfiniteGrid.h"

#include "ocf/core/Engine.h"
#include "ocf/renderer/IndexBuffer.h"
#include "ocf/renderer/Material.h"
#include "ocf/renderer/MaterialInstance.h"
#include "ocf/renderer/Renderer.h"
#include "ocf/renderer/VertexBuffer.h"
#include "ocf/resource/EngineResources.h"
#include "ocf/rhi/Device.h"
#include "ocf/rhi/PipelineState.h"

#include <algorithm>
#include <cstdint>

namespace ocf {

InfiniteGrid::InfiniteGrid(Engine& engine, const InfiniteGridParams& params)
    : m_engine(engine)
{
    auto& device = m_engine.getDevice();
    const auto vertexShaderCode = OCF_ENGINE_RESOURCE(INFINITE_GRID_VERT_SPV);
    m_vertexShader = device.createShaderModule(rhi::ShaderStage::Vertex, vertexShaderCode.data(),
                                               vertexShaderCode.size(), "main");
    const auto fragmentShaderCode = OCF_ENGINE_RESOURCE(INFINITE_GRID_FRAG_SPV);
    m_fragmentShader =
        device.createShaderModule(rhi::ShaderStage::Fragment, fragmentShaderCode.data(),
                                  fragmentShaderCode.size(), "main");

    m_material =
        Material::Builder()
            .uniformBlock(0, "GridParameters", 80)
            .uniformMember("GridParameters", "color", rhi::UniformType::Float4, 0, 16)
            .uniformMember("GridParameters", "majorColor", rhi::UniformType::Float4, 16, 16)
            .uniformMember("GridParameters", "axisColorX", rhi::UniformType::Float4, 32, 16)
            .uniformMember("GridParameters", "axisColorZ", rhi::UniformType::Float4, 48, 16)
            .uniformMember("GridParameters", "cellSize", rhi::UniformType::Float, 64, 4)
            .uniformMember("GridParameters", "majorInterval", rhi::UniformType::Float, 68, 4)
            .uniformMember("GridParameters", "lineWidth", rhi::UniformType::Float, 72, 4)
            .uniformMember("GridParameters", "fadeDistance", rhi::UniformType::Float, 76, 4)
            .build(m_engine);
    m_materialInstance = m_material->createInstance();
    setParams(params);

    createQuad();
    createPipeline();

    m_renderables.push_back(new Renderable(m_vertexBuffer, m_indexBuffer, m_materialInstance,
                                           m_pipeline, AlphaMode::Blend));
}

InfiniteGrid::~InfiniteGrid()
{
    for (Renderable* renderable : m_renderables) {
        delete renderable;
    }
    m_renderables.clear();

    // The device defers destruction until in-flight frames are done with the buffers
    m_vertexBuffer->terminate(m_engine);
    delete m_vertexBuffer;
    m_indexBuffer->terminate(m_engine);
    delete m_indexBuffer;

    auto& device = m_engine.getDevice();
    device.destroyPipeline(m_pipeline);
    device.destroyShaderModule(m_vertexShader);
    device.destroyShaderModule(m_fragmentShader);

    m_material->terminate(m_engine);
    delete m_material;
}

void InfiniteGrid::setParams(const InfiniteGridParams& params)
{
    m_params = params;
    // The shader divides by these, and by the logarithm of the interval
    m_params.cellSize = std::max(m_params.cellSize, 1e-4f);
    m_params.majorInterval = std::max(m_params.majorInterval, 2.0f);
    m_params.lineWidth = std::max(m_params.lineWidth, 0.0f);
    m_params.fadeDistance = std::max(m_params.fadeDistance, 1e-3f);

    // The renderer commits the change for each frame
    m_materialInstance->setParameter("color", m_params.color);
    m_materialInstance->setParameter("majorColor", m_params.majorColor);
    m_materialInstance->setParameter("axisColorX", m_params.axisColorX);
    m_materialInstance->setParameter("axisColorZ", m_params.axisColorZ);
    m_materialInstance->setParameter("cellSize", m_params.cellSize);
    m_materialInstance->setParameter("majorInterval", m_params.majorInterval);
    m_materialInstance->setParameter("lineWidth", m_params.lineWidth);
    m_materialInstance->setParameter("fadeDistance", m_params.fadeDistance);
}

void InfiniteGrid::createQuad()
{
    // The vertex shader scales and moves the quad to cover the plane around the camera
    const float vertices[] = {
        -1.0f, 0.0f, -1.0f, //
        -1.0f, 0.0f, 1.0f,  //
        1.0f,  0.0f, 1.0f,  //
        1.0f,  0.0f, -1.0f, //
    };
    const uint32_t indices[] = {0, 1, 2, 0, 2, 3};

    m_vertexBuffer = VertexBuffer::Builder()
                         .attribute(VertexAttribute::Position, VertexBuffer::AttributeType::Float3,
                                    sizeof(float) * 3, 0)
                         .bufferCount(1)
                         .vertexCount(4)
                         .build(m_engine);
    m_vertexBuffer->setBufferData(m_engine, vertices, sizeof(vertices), 0);

    m_indexBuffer = IndexBuffer::Builder()
                        .indexType(IndexBuffer::IndexType::Uint)
                        .indexCount(6)
                        .build(m_engine);
    m_indexBuffer->setBufferData(m_engine, indices, sizeof(indices), 0);
}

void InfiniteGrid::createPipeline()
{
    Material* uboMaterial = m_engine.getRenderer().getUBOMaterial();

    rhi::PipelineState pipeline;
    pipeline.vertexShader = m_vertexShader;
    pipeline.fragmentShader = m_fragmentShader;
    pipeline.vertexBufferInfo = m_vertexBuffer->getVertexBufferInfoHandle();
    pipeline.pipelineLayout.setLayout[0] = uboMaterial->getDescriptorSetLayout().getHandle();
    pipeline.pipelineLayout.setLayout[1] = m_material->getDescriptorSetLayout().getHandle();
    pipeline.pipelineLayout.pushConstant = Renderer::OBJECT_PUSH_CONSTANT_RANGE;

    // Premultiplied alpha blending, visible from both sides of the plane
    rhi::RasterState& raster = pipeline.rasterState;
    raster.bits.culling = rhi::CullingMode::None;
    raster.bits.blendFunctionSrcColor = rhi::BlendFunction::One;
    raster.bits.blendFunctionDstColor = rhi::BlendFunction::OneMinusSrcAlpha;
    raster.bits.blendEquationColor = rhi::BlendEquation::Add;
    raster.bits.blendFunctionSrcAlpha = rhi::BlendFunction::One;
    raster.bits.blendFunctionDstAlpha = rhi::BlendFunction::OneMinusSrcAlpha;
    raster.bits.blendEquationAlpha = rhi::BlendEquation::Add;
    raster.bits.depthWriteEnable = false;

    m_pipeline = m_engine.getDevice().createPipeline(pipeline);
}

} // namespace ocf
