// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <string>

#include "auth/nexiloop_greetings.h"
#include "shell/island/island_state.h"
#include "shell/scene/decoration_scene.h"
#include "wm/stage_manager.h"
#include "wm/window_snap.h"

using namespace cutefish;

static void testIslandPriorityStateMachine()
{
    shell::IslandStateMachine sm;
    assert(sm.priority() == shell::IslandPriority::Idle);
    assert(!sm.lazyViewsAllocated()); // zero child views allocated at idle!

    // P2 Tri-island caps at 3 simultaneous activities
    sm.upsertActivity({"a1", "media", "Harbour Lights", "mpv"});
    sm.upsertActivity({"a2", "recording", "Screen Recording", "00:12"});
    sm.upsertActivity({"a3", "timer", "Pomodoro", "24:59"});
    sm.upsertActivity({"a4", "download", "ISO", "42%"});
    assert(sm.priority() == shell::IslandPriority::Compact);
    assert(sm.activities().size() == 3);

    // P3 HUD rises above P2
    assert(sm.showHud("volume", "Volume", 0.65));
    assert(sm.priority() == shell::IslandPriority::Hud);

    // P5 Approval cannot be displaced by HUD or Expanded/Spotlight
    const std::string tokPath = "/tmp/nxp-island-test-apr.json";
    {
        std::ofstream ofs(tokPath, std::ios::trunc);
        ofs << "{\"approvalId\":\"apr-1\",\"verdict\":\"pending\",\"used\":false}\n";
    }
    sm.presentApproval({"apr-1", "opencode", "Hide top bar", "Consequential change", tokPath});
    assert(sm.priority() == shell::IslandPriority::Approval);
    assert(!sm.showHud("volume", "Volume", 0.90));
    assert(!sm.openTab(shell::IslandTab::Spotlight));
    assert(sm.priority() == shell::IslandPriority::Approval);

    assert(sm.resolveApproval(false));
    assert(sm.priority() != shell::IslandPriority::Approval);
    assert(sm.toast().active && sm.toast().warning);
    {
        std::ifstream ifs(tokPath);
        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        assert(body.find("\"denied\"") != std::string::npos);
    }
    std::filesystem::remove(tokPath);

    // P4 Expanded allocates lazy views on demand
    assert(sm.openTab(shell::IslandTab::Widgets));
    assert(sm.priority() == shell::IslandPriority::Expanded);
    assert(sm.lazyViewsAllocated());
    sm.collapseExpanded();
}

static void testDeclarativeSceneSecurity()
{
    shell::DecorationScene scene;
    // Rejects executable fields
    assert(!scene.loadFromJson("{\"schema\":\"nexiloop.scene.v1\",\"script\":\"evil()\",\"layers\":[]}"));
    // Loads Forest declarative layers
    assert(scene.loadFromJson("{\"schema\":\"nexiloop.scene.v1\",\"id\":\"forest\",\"layers\":[{\"type\":\"gradient\"},{\"type\":\"mist\"},{\"type\":\"silhouette\"},{\"type\":\"particles\"}]}"));
    assert(scene.active());
    assert(scene.id() == "forest");
    assert(scene.layers().size() == 4);
}

static void testStageManagerAndSnapLayouts()
{
    wm::StageManager stage;
    stage.setEnabled(true);
    stage.registerWindow(1, "solyra-term", "Terminal");
    stage.registerWindow(2, "cutefish-filemanager", "Files");
    stage.registerWindow(3, "cupertino-settings", "Settings");
    assert(stage.activeWindowId() == 1);

    const base::Rect work(0, 32, 1920, 1048);
    const base::Rect stageArea = stage.activeStageArea(work);
    assert(stageArea.x() > 0 && stageArea.width() < work.width());

    const auto cards = stage.stripCards(work);
    assert(cards.size() == 2);
    const base::Point clickPt(cards[0].stripRect.x() + 10, cards[0].stripRect.y() + 10);
    assert(stage.swapAtPoint(clickPt, work) == cards[0].windowId);
    assert(stage.activeWindowId() == cards[0].windowId);

    const base::Rect left = wm::snapLayoutBounds(wm::SnapLayoutPreset::LeftHalf, work, 8);
    const base::Rect right = wm::snapLayoutBounds(wm::SnapLayoutPreset::RightHalf, work, 8);
    assert(left.x() == 0 && right.x() == left.width() + 8);
    assert(left.height() == work.height() && right.height() == work.height());

    const base::Rect two3 = wm::snapLayoutBounds(wm::SnapLayoutPreset::LeftTwoThirds, work, 8);
    const base::Rect one3 = wm::snapLayoutBounds(wm::SnapLayoutPreset::RightOneThird, work, 8);
    assert(two3.width() > one3.width());
}

static void test19RotatingGreetingsAndLockLayouts()
{
    assert(auth::NexiloopGreetings::all().size() == 19);
    assert(auth::NexiloopGreetings::byId(0).name == "Favourite");

    const std::string stFile = "/tmp/nxp-greeting-rot-test.state";
    std::filesystem::remove(stFile);
    std::set<int> seen;
    for (int i = 0; i < 19; ++i)
        seen.insert(auth::NexiloopGreetings::nextRotating(stFile).id);
    assert(seen.size() == 19); // every greeting appears once before reshuffling!
    std::filesystem::remove(stFile);

    assert(auth::parseLockLayout("editorial") == auth::LockLayout::Editorial);
    assert(auth::parseLockLayout("glance") == auth::LockLayout::Glance);
    assert(auth::parseLockLayout("lyrics") == auth::LockLayout::Lyrics);
}

int main()
{
    testIslandPriorityStateMachine();
    testDeclarativeSceneSecurity();
    testStageManagerAndSnapLayouts();
    test19RotatingGreetingsAndLockLayouts();
    std::cout << "nexiloop_shell_test: ALL 4 SUITES PASSED\n";
    return 0;
}
