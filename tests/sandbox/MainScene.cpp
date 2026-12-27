// SPDX-License-Identifier: MIT
#include "MainScene.h"

#include "AnimationTest.h"
#include "AudioSystemTest.h"
#include "FirstPersonCameraTest.h"
#include "InputSystemTest.h"
#include "MeshInstanceTest.h"
#include "PrimitiveMeshTest.h"
#include "RenderTargetTest.h"
#include "SpriteSheetTest.h"
#include "SpriteTest.h"
#include "TileMapTest.h"

#include <ocf/scene/SceneManager.h>

#include <imgui.h>

using namespace ocf;

void MainScene::onEnter()
{
    initializeScene();
}

void MainScene::onImGui()
{
    ImGui::Begin("MainScene");

    if (ImGui::Button("AudioSystem Test")) {
        getSceneManager().change<AudioSystemTest>();
    }
    
    if (ImGui::Button("InputSystem Test")) {
        getSceneManager().change<InputSystemTest>();
    }

    if (ImGui::Button("MeshInstance Test")) {
        getSceneManager().change<MeshInstanceTest>();
    }

    if (ImGui::Button("PrimitiveMesh Test")) {
        getSceneManager().change<PrimitiveMeshTest>();
    }

    if (ImGui::Button("FirstPersonCamera Test")) {
        getSceneManager().change<FirstPersonCameraTest>();
    }

    if (ImGui::Button("Sprite Test")) {
        getSceneManager().change<SpriteTest>();
    }

    if (ImGui::Button("SpriteSheet Test")) {
        getSceneManager().change<SpriteSheetTest>();
    }

    if (ImGui::Button("Animation Test")) {
        getSceneManager().change<AnimationTest>();
    }

    if (ImGui::Button("RenderTarget Test")) {
        getSceneManager().change<RenderTargetTest>();
    }
  
    if (ImGui::Button("TileMap Test")) {
        getSceneManager().change<TileMapTest>();
    }

    ImGui::End();
}
