// SPDX-FileCopyrightText: 2026 nexiloopOS Contributors
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "base/paths.h"
#include "compositor/compositor.h"
#include "core/main_loop.h"
#include "fake_renderer.h"
#include "input/input_manager.h"
#include "input/seat.h"
#include "loop_test_util.h"
#include "scene/node.h"
#include "scene/scene.h"
#include "shell/island/island.h"
#include "shell/scene/decoration_scene.h"
#include "shell/shell.h"
#include "temporary_directory.h"
#include "wm/window_manager.h"

namespace {

using namespace cutefish;

class NexiloopIslandTest : public testing::Test
{
protected:
    scene::Scene scene;
    scene::Node *surfaceContainer = scene.root()->addChild(std::make_unique<scene::Node>("surfaces"));
    compositor::Compositor compositor {surfaceContainer};
    testsupport::FakeRenderer renderer;
    input::Seat seat {&compositor};
    input::InputManager input {&seat};
    wm::WindowManager manager {&compositor, &seat};
    test::TemporaryDirectory directory;
    std::unique_ptr<shell::Shell> shell;
    std::unique_ptr<shell::Island> island;

    void SetUp() override
    {
        setenv("HOME", directory.path().c_str(), 1);
        setenv("XDG_DATA_HOME", directory.filePath(".local/share").c_str(), 1);
        setenv("XDG_CONFIG_HOME", directory.filePath(".config").c_str(), 1);
        scene.setSize({1440, 960});
        manager.setOutputBounds({0, 0, 1440, 960});
        input.setBounds({1440, 960});
        input.setEventSink(&manager);
        shell::ShellEnvironment env {&compositor, &manager, &seat};
        env.servicesSettings = directory.filePath("services.conf");
        shell = std::make_unique<shell::Shell>(env);
        island = std::make_unique<shell::Island>(shell.get(), nullptr);
    }
};

TEST_F(NexiloopIslandTest, LazyTabAllocationAtIdleAndOnSwitch)
{
    EXPECT_EQ(shell::Island::State::Idle, island->state());
    EXPECT_EQ(0, island->lazyAllocatedTabCount());

    island->setTab(shell::Island::Tab::Calendar);
    EXPECT_EQ(shell::Island::State::Open, island->state());
    EXPECT_TRUE(island->hasLazyTabViewAllocated(shell::Island::Tab::Calendar));
    EXPECT_FALSE(island->hasLazyTabViewAllocated(shell::Island::Tab::Mixer));
    EXPECT_FALSE(island->hasLazyTabViewAllocated(shell::Island::Tab::Shelf));
    EXPECT_EQ(1, island->lazyAllocatedTabCount());

    island->setTab(shell::Island::Tab::Mixer);
    EXPECT_TRUE(island->hasLazyTabViewAllocated(shell::Island::Tab::Mixer));
    EXPECT_EQ(2, island->lazyAllocatedTabCount());
}

TEST_F(NexiloopIslandTest, CalendarMondayStartFormulaHandlesAllDays)
{
    // 2026-12-01 (Tue: tm_wday=2, tm_mday=1) -> Monday-first column 1 (Tuesday).
    EXPECT_EQ(1, shell::Island::mondayStartColumnForDay(2, 1));
    // 2026-12-15 (Tue: tm_wday=2, tm_mday=15) -> 1st of month still Tuesday -> col 1.
    EXPECT_EQ(1, shell::Island::mondayStartColumnForDay(2, 15));
    // 2026-11-30 (Mon: tm_wday=1, tm_mday=30) -> Nov 1 2026 was Sunday -> col 6.
    EXPECT_EQ(6, shell::Island::mondayStartColumnForDay(1, 30));
    // 2026-06-01 (Mon: tm_wday=1, tm_mday=1) -> Monday -> col 0.
    EXPECT_EQ(0, shell::Island::mondayStartColumnForDay(1, 1));
}

TEST_F(NexiloopIslandTest, TriIslandAndPriority5ApprovalGate)
{
    island->post("cal", "Standup", "10:00");
    island->post("agent", "opencode", "Scanning");
    island->post("timer", "Pomodoro", "24:55");
    EXPECT_EQ(shell::Island::State::Activity, island->state());
    EXPECT_TRUE(island->isTriIsland());

    const std::string tokPath = directory.filePath("apr-1.json");
    bool resolvedCalled = false;
    bool resolvedVerdict = true;
    auto sub = island->approvalResolved.connect([&](const std::string &id, bool allowed) {
        resolvedCalled = (id == "apr-1");
        resolvedVerdict = allowed;
    });
    (void)sub;

    island->approve("apr-1", "opencode", "Hide top bar", "Requested by task", tokPath);
    EXPECT_EQ(shell::Island::State::Approval, island->state());

    // Lower priority events cannot displace P5 Approval.
    island->hud("volume", 0.75, "75%");
    EXPECT_EQ(shell::Island::State::Approval, island->state());
    island->open();
    EXPECT_EQ(shell::Island::State::Approval, island->state());
    island->setTab(shell::Island::Tab::Spotlight);
    EXPECT_EQ(shell::Island::State::Approval, island->state());

    EXPECT_TRUE(island->resolveApproval(false));
    EXPECT_TRUE(resolvedCalled);
    EXPECT_FALSE(resolvedVerdict);
    EXPECT_NE(shell::Island::State::Approval, island->state());

    std::ifstream ifs(tokPath);
    std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    EXPECT_NE(std::string::npos, body.find("\"denied\""));
}

TEST_F(NexiloopIslandTest, ShelfZipAndDeclarativeConiferScene)
{
    namespace fs = std::filesystem;
    const std::string shelfDir = base::paths::dataHome() + "/nexiloop/shelf";
    fs::create_directories(shelfDir);
    {
        std::ofstream f(shelfDir + "/readme.txt");
        f << "nexiloopOS shelf test payload\n";
    }
    const std::string zip = island->compressSelectedShelfToZip();
    EXPECT_FALSE(zip.empty());
    EXPECT_TRUE(fs::exists(zip));

    shell::DecorationScene bad;
    EXPECT_FALSE(bad.loadFromJson("{\"schema\":\"nexiloop.scene.v1\",\"script\":\"rm -rf\",\"layers\":[]}"));
    EXPECT_FALSE(bad.active());

    const std::string forestJson =
            "{\"schema\":\"nexiloop.scene.v1\",\"id\":\"forest\","
            "\"layers\":[{\"type\":\"gradient\"},{\"type\":\"mist\"},{\"type\":\"silhouette\"},{\"type\":\"particles\"}]}";
    EXPECT_TRUE(island->applyScene(forestJson));
    EXPECT_TRUE(island->scene().active());
    EXPECT_EQ("forest", island->scene().id());
    EXPECT_EQ(4u, island->scene().layers().size());
    island->clearScene();
    EXPECT_FALSE(island->scene().active());
}

} // namespace
