// SPDX-License-Identifier: MIT
#include "ChessRenderer.h"

#include "MarbleTexture.h"

#include <ocf/core/Engine.h>
#include <ocf/platform/FileSystem.h>
#include <ocf/renderer/IndexBuffer.h>
#include <ocf/renderer/Material.h>
#include <ocf/renderer/MaterialInstance.h>
#include <ocf/renderer/Renderer.h>
#include <ocf/renderer/Texture.h>
#include <ocf/renderer/VertexBuffer.h>
#include <ocf/rhi/Device.h>
#include <ocf/rhi/PipelineState.h>

#include <cmath>
#include <cstddef>

using namespace ocf;

namespace {

// The materials of the GLUT chess demo. The alpha of diffuse is the opacity, and that of specular
// is the shininess.
struct Colors {
    math::vec4 ambient;
    math::vec4 diffuse;
    math::vec4 specular;
};

const Colors COPPER = {
    {0.24f, 0.2f, 0.07f, 1.0f}, {0.75f, 0.61f, 0.22f, 1.0f}, {0.32f, 0.25f, 0.17f, 40.0f}};
const Colors DARK = {
    {0.1f, 0.1f, 0.1f, 1.0f}, {0.6f, 0.6f, 0.6f, 1.0f}, {0.25f, 0.25f, 0.25f, 40.0f}};
const Colors BORDER = {
    {0.24f, 0.2f, 0.07f, 1.0f}, {0.75f, 0.61f, 0.22f, 1.0f}, {0.32f, 0.25f, 0.17f, 90.0f}};
const Colors WHITE_SQUARES = {
    {0.7f, 0.7f, 0.4f, 1.0f}, {0.8f, 0.7f, 0.4f, 0.5f}, {0.8f, 0.7f, 0.4f, 40.0f}};
const Colors BLACK_SQUARES = {
    {0.2f, 0.1f, 0.1f, 1.0f}, {0.2f, 0.1f, 0.0f, 0.5f}, {0.5f, 0.5f, 0.5f, 40.0f}};
// Plain white
const Colors BASE_PLANE = {
    {1.0f, 1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};

void setColors(MaterialInstance* instance, const Colors& colors)
{
    instance->setParameter("ambient", colors.ambient);
    instance->setParameter("diffuse", colors.diffuse);
    instance->setParameter("specular", colors.specular);
}

Texture* createTexture(Engine& engine, MarbleStyle style)
{
    std::vector<uint8_t> pixels = generateMarbleTexture(style);
    Texture* texture = Texture::Builder()
                           .width(MARBLE_TEXTURE_SIZE)
                           .height(MARBLE_TEXTURE_SIZE)
                           .levels(1)
                           .sampler(Texture::Sampler::Sampler2D)
                           .format(Texture::InternalFormat::RGBA8)
                           .build(engine);
    texture->setImage(engine, 0,
                      Texture::PixelBufferDescriptor(pixels.data(), pixels.size(),
                                                     Texture::Format::RGBA, Texture::Type::Ubyte,
                                                     nullptr));
    return texture;
}

} // namespace

ChessResources::ChessResources(Engine& engine)
    : m_engine(engine)
{
    for (size_t i = 0; i < PIECE_TYPE_COUNT; i++) {
        m_pieceMeshes[i] = createPieceMesh(static_cast<PieceType>(i));
    }
    m_basePlaneMesh = createBoardMesh(createBasePlaneMeshData());
    m_borderMesh = createBoardMesh(createBorderMeshData());
    m_whiteSquaresMesh = createBoardMesh(createSquaresMeshData(PieceColor::White));
    m_blackSquaresMesh = createBoardMesh(createSquaresMeshData(PieceColor::Black));

    createTextures();
    createMaterials();
    createPipelines();
}

ChessResources::~ChessResources()
{
    // The device defers destruction until in-flight frames are done with the resources
    for (PieceMesh& mesh : m_pieceMeshes) {
        destroyMesh(mesh);
    }
    for (Mesh* mesh : {&m_basePlaneMesh, &m_borderMesh, &m_whiteSquaresMesh, &m_blackSquaresMesh}) {
        destroyMesh(*mesh);
    }

    auto& device = m_engine.getDevice();
    for (const auto pipeline : {m_piecePipeline, m_mirroredPiecePipeline, m_basePlanePipeline,
                                m_borderPipeline, m_squaresPipeline}) {
        device.destroyPipeline(pipeline);
    }

    for (Material* material : {m_pieceMaterial, m_boardMaterial}) {
        material->terminate(m_engine);
        delete material;
    }

    for (Texture* texture : {m_whiteTexture, m_blackTexture, m_borderTexture}) {
        texture->terminate(m_engine);
        delete texture;
    }
}

ChessResources::PieceMesh ChessResources::createPieceMesh(PieceType type)
{
    using AttributeType = VertexBuffer::AttributeType;
    constexpr uint8_t stride = sizeof(PieceVertex);

    const PieceMeshData data = createPieceMeshData(type);

    PieceMesh mesh;
    mesh.height = data.height;
    mesh.radius = data.radius;
    mesh.vertexBuffer = VertexBuffer::Builder()
                            .attribute(VertexAttribute::Position, AttributeType::Float3, stride,
                                       offsetof(PieceVertex, position))
                            .attribute(VertexAttribute::Normal, AttributeType::Float3, stride,
                                       offsetof(PieceVertex, normal))
                            .attribute(VertexAttribute::Custom0, AttributeType::Float2, stride,
                                       offsetof(PieceVertex, deform))
                            .bufferCount(1)
                            .vertexCount(static_cast<uint32_t>(data.vertices.size()))
                            .build(m_engine);
    mesh.vertexBuffer->setBufferData(m_engine, data.vertices.data(),
                                     data.vertices.size() * sizeof(PieceVertex), 0);
    mesh.indexBuffer = createIndexBuffer(data.indices);
    return mesh;
}

ChessResources::Mesh ChessResources::createBoardMesh(const BoardMeshData& data)
{
    using AttributeType = VertexBuffer::AttributeType;
    constexpr uint8_t stride = sizeof(BoardVertex);

    Mesh mesh;
    mesh.vertexBuffer = VertexBuffer::Builder()
                            .attribute(VertexAttribute::Position, AttributeType::Float3, stride,
                                       offsetof(BoardVertex, position))
                            .attribute(VertexAttribute::Normal, AttributeType::Float3, stride,
                                       offsetof(BoardVertex, normal))
                            .attribute(VertexAttribute::TexCoord0, AttributeType::Float2, stride,
                                       offsetof(BoardVertex, uv))
                            .bufferCount(1)
                            .vertexCount(static_cast<uint32_t>(data.vertices.size()))
                            .build(m_engine);
    mesh.vertexBuffer->setBufferData(m_engine, data.vertices.data(),
                                     data.vertices.size() * sizeof(BoardVertex), 0);
    mesh.indexBuffer = createIndexBuffer(data.indices);
    return mesh;
}

IndexBuffer* ChessResources::createIndexBuffer(std::span<const uint32_t> indices)
{
    IndexBuffer* indexBuffer = IndexBuffer::Builder()
                                   .indexType(IndexBuffer::IndexType::Uint)
                                   .indexCount(static_cast<uint32_t>(indices.size()))
                                   .build(m_engine);
    indexBuffer->setBufferData(m_engine, indices.data(), indices.size_bytes(), 0);
    return indexBuffer;
}

void ChessResources::destroyMesh(Mesh& mesh)
{
    mesh.vertexBuffer->terminate(m_engine);
    delete mesh.vertexBuffer;
    mesh.indexBuffer->terminate(m_engine);
    delete mesh.indexBuffer;
}

void ChessResources::createTextures()
{
    m_whiteTexture = createTexture(m_engine, MarbleStyle::White);
    m_blackTexture = createTexture(m_engine, MarbleStyle::Black);
    m_borderTexture = createTexture(m_engine, MarbleStyle::Border);
}

void ChessResources::createMaterials()
{
    m_pieceMaterial =
        Material::Builder()
            .uniformBlock(0, "PieceParameters", 64)
            .uniformMember("PieceParameters", "ambient", rhi::UniformType::Float4, 0, 16)
            .uniformMember("PieceParameters", "diffuse", rhi::UniformType::Float4, 16, 16)
            .uniformMember("PieceParameters", "specular", rhi::UniformType::Float4, 32, 16)
            .uniformMember("PieceParameters", "cosPhase", rhi::UniformType::Float, 48, 4)
            .build(m_engine);
    m_boardMaterial =
        Material::Builder()
            .uniformBlock(0, "BoardParameters", 64)
            .uniformMember("BoardParameters", "ambient", rhi::UniformType::Float4, 0, 16)
            .uniformMember("BoardParameters", "diffuse", rhi::UniformType::Float4, 16, 16)
            .uniformMember("BoardParameters", "specular", rhi::UniformType::Float4, 32, 16)
            .uniformMember("BoardParameters", "textured", rhi::UniformType::Int, 48, 4)
            .texture(1, "marbleTexture")
            .build(m_engine);
}

void ChessResources::createPipelines()
{
    auto& device = m_engine.getDevice();
    FileSystem* fileSystem = FileSystem::getInstance();
    const auto loadShader = [&](rhi::ShaderStage stage, const char* path) {
        return device.createShaderModule(stage, fileSystem->getAssetFullPath(path));
    };

    const Material* viewMaterial = m_engine.getRenderer().getUBOMaterial();

    rhi::PipelineState pipeline;
    pipeline.pipelineLayout.setLayout[0] = viewMaterial->getDescriptorSetLayout().getHandle();
    pipeline.pipelineLayout.pushConstant = Renderer::OBJECT_PUSH_CONSTANT_RANGE;

    // The meshes of the pieces have the same vertex layout, and so do those of the board
    const auto pieceVertexShader =
        loadShader(rhi::ShaderStage::Vertex, "shaders/chess_piece.vert.spv");
    const auto pieceFragmentShader =
        loadShader(rhi::ShaderStage::Fragment, "shaders/chess_piece.frag.spv");
    pipeline.vertexShader = pieceVertexShader;
    pipeline.fragmentShader = pieceFragmentShader;
    pipeline.vertexBufferInfo =
        getPieceMesh(PieceType::Pawn).vertexBuffer->getVertexBufferInfoHandle();
    pipeline.pipelineLayout.setLayout[1] = m_pieceMaterial->getDescriptorSetLayout().getHandle();
    m_piecePipeline = device.createPipeline(pipeline);
    // Mirroring reverses the winding
    pipeline.rasterState.bits.culling = rhi::CullingMode::Front;
    m_mirroredPiecePipeline = device.createPipeline(pipeline);

    const auto boardVertexShader =
        loadShader(rhi::ShaderStage::Vertex, "shaders/chess_board.vert.spv");
    const auto boardFragmentShader =
        loadShader(rhi::ShaderStage::Fragment, "shaders/chess_board.frag.spv");
    pipeline.vertexShader = boardVertexShader;
    pipeline.fragmentShader = boardFragmentShader;
    pipeline.vertexBufferInfo = m_borderMesh.vertexBuffer->getVertexBufferInfoHandle();
    pipeline.pipelineLayout.setLayout[1] = m_boardMaterial->getDescriptorSetLayout().getHandle();
    pipeline.rasterState = rhi::RasterState();
    m_borderPipeline = device.createPipeline(pipeline);

    pipeline.rasterState.bits.depthWriteEnable = false;
    m_basePlanePipeline = device.createPipeline(pipeline);

    rhi::RasterState& raster = pipeline.rasterState;
    raster.bits.blendFunctionSrcColor = rhi::BlendFunction::SrcAlpha;
    raster.bits.blendFunctionDstColor = rhi::BlendFunction::OneMinusSrcAlpha;
    raster.bits.blendFunctionSrcAlpha = rhi::BlendFunction::One;
    raster.bits.blendFunctionDstAlpha = rhi::BlendFunction::OneMinusSrcAlpha;
    m_squaresPipeline = device.createPipeline(pipeline);

    for (const auto shader :
         {pieceVertexShader, pieceFragmentShader, boardVertexShader, boardFragmentShader}) {
        device.destroyShaderModule(shader);
    }
}

BoardRenderer::BoardRenderer(ChessResources& resources)
{
    const TextureSampler sampler(TextureSampler::MinFilter::Linear,
                                 TextureSampler::MagFilter::Linear,
                                 TextureSampler::WrapMode::Repeat);
    const auto add = [&](const ChessResources::Mesh& mesh, const Colors& colors, Texture* texture,
                         rhi::PipelineHandle pipeline, AlphaMode alphaMode) {
        MaterialInstance* instance = resources.m_boardMaterial->createInstance();
        setColors(instance, colors);
        instance->setParameter("textured", 0);
        instance->setParameter("marbleTexture", texture, sampler);
        m_renderables.push_back(
            new Renderable(mesh.vertexBuffer, mesh.indexBuffer, instance, pipeline, alphaMode));
        return instance;
    };

    add(resources.m_basePlaneMesh, BASE_PLANE, resources.m_whiteTexture,
        resources.m_basePlanePipeline, AlphaMode::Opaque);
    m_texturedMaterials = {
        add(resources.m_borderMesh, BORDER, resources.m_borderTexture, resources.m_borderPipeline,
            AlphaMode::Opaque),
        add(resources.m_whiteSquaresMesh, WHITE_SQUARES, resources.m_whiteTexture,
            resources.m_squaresPipeline, AlphaMode::Blend),
        add(resources.m_blackSquaresMesh, BLACK_SQUARES, resources.m_blackTexture,
            resources.m_squaresPipeline, AlphaMode::Blend),
    };
}

BoardRenderer::~BoardRenderer()
{
    for (Renderable* renderable : m_renderables) {
        delete renderable;
    }
    m_renderables.clear();
}

void BoardRenderer::setTextured(bool textured)
{
    for (MaterialInstance* instance : m_texturedMaterials) {
        instance->setParameter("textured", textured ? 1 : 0);
    }
}

PieceRenderer::PieceRenderer(ChessResources& resources, PieceType type, PieceColor color,
                             bool mirrored)
    : m_materialInstance(resources.m_pieceMaterial->createInstance())
{
    setColors(m_materialInstance, color == PieceColor::White ? COPPER : DARK);
    setPhase(REST_PHASE);

    const ChessResources::PieceMesh& mesh = resources.getPieceMesh(type);
    m_renderables.push_back(
        new Renderable(mesh.vertexBuffer, mesh.indexBuffer, m_materialInstance,
                       mirrored ? resources.m_mirroredPiecePipeline : resources.m_piecePipeline));
}

PieceRenderer::~PieceRenderer()
{
    for (Renderable* renderable : m_renderables) {
        delete renderable;
    }
    m_renderables.clear();
}

void PieceRenderer::setPhase(float phase)
{
    m_materialInstance->setParameter("cosPhase", std::cos(phase));
}
