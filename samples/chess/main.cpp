// SPDX-License-Identifier: MIT
#include "ChessScene.h"

#include <ocf/core/Engine.h>
#include <ocf/platform/Application.h>
#include <ocf/scene/SceneManager.h>

using namespace ocf;

int main()
{
    Application::Config config;
    config.title = "Chess";
    config.resizeable = true;

    Application::getInstance().run(
        config, [](Engine& engine) { engine.getSceneManager().change<ChessScene>(); }, nullptr,
        1000, 800);
}
