// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/core/Reference.h"
#include "ocf/scene/Component.h"

#include <memory>
#include <string_view>

namespace ocf {

class Mesh;
class Material;
class MaterialInstance;
class Engine;

class MeshInstance : public Component {
public:
    /** @brief The shaders built into the engine. */
    enum class Shader {
        BasicPbr,   // Lit, with the metallic-roughness material of the mesh
        UnlitColor, // Vertex colors without lighting, for lines such as PrimitiveMesh::createGrid()
    };

    explicit MeshInstance(Engine& engine, Shader shader = Shader::BasicPbr);

    /** @brief Use custom shaders, given by the full paths of the compiled files. */
    MeshInstance(Engine& engine, std::string_view vertexShaderPath,
                 std::string_view fragmentShaderPath);
    ~MeshInstance() override;

    void clear();

    void setMesh(const Ref<Mesh>& mesh);

    Ref<Mesh> getMesh() const noexcept;

    MaterialInstance* getMaterialInstance() const noexcept
    {
        return m_materialInstance;
    }

private:
    void createMaterial();

    Engine& m_engine;
    Ref<Mesh> m_mesh;
    rhi::ShaderModuleHandle m_vertexShader;
    rhi::ShaderModuleHandle m_fragmentShader;
    Material* m_material = nullptr;
    MaterialInstance* m_materialInstance = nullptr;
};

} // namespace ocf
