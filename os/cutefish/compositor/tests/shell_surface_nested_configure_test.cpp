// Regression test for nested configure scopes (ported fix from the devin-nexiloopOS-rewrite
// branch, e979a85c): a window state change can synchronously re-enter ShellSurface (here an
// observer un-maximizes inside the maximize), which used to hit assert(!m_scopedConfigure).
// The outer scope now coalesces the inner one's configure into a single configure.

#include "shell_surface_test_fixture.h"
#include "wm/window_observer.h"

namespace {

class ReenterOnMaximize final : public wm::WindowObserver
{
public:
    explicit ReenterOnMaximize(ShellSurface *shell) : m_shell(shell) { }
    void onWindowStateTypeChanged(wm::Window *window, wm::WindowStateType) override
    {
        if (m_done || !window->state()->isMaximized())
            return;
        m_done = true;
        m_shell->unmaximize(); // re-enters ShellSurface while maximize()'s scope is open
    }
    bool m_done = false;

private:
    ShellSurface *m_shell;
};

} // namespace

TEST_F(ShellSurfaceTest, NestedConfigureScopesCoalesceInsteadOfCrashing)
{
    Recorder *recorder = nullptr;
    ShellSurface *shell = makeMappedToplevel(base::Size(300, 200), &recorder);
    ASSERT_NE(nullptr, shell->window());
    const size_t before = recorder->configures.size();

    ReenterOnMaximize observer(shell);
    shell->window()->addObserver(&observer);
    shell->maximize();
    shell->window()->removeObserver(&observer);

    EXPECT_TRUE(observer.m_done);
    // One configure for the outer scope, not one per scope.
    EXPECT_EQ(before + 1, recorder->configures.size());
    EXPECT_FALSE(shell->window()->state()->isMaximized());
}
