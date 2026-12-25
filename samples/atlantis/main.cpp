// SPDX-License-Identifier: MIT
#include "AtlantisScene.h"

#include <ocf/core/Engine.h>
#include <ocf/platform/Application.h>
#include <ocf/scene/SceneManager.h>

using namespace ocf;

int main()
{
    Application::Config config;
    config.title = "Atlantis";
    config.resizeable = true;

    Application::getInstance().run(
        config, [](Engine& engine) { engine.getSceneManager().change<AtlantisScene>(); }, nullptr,
        1000, 500);
}
