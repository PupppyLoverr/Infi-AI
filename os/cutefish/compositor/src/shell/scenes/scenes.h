// nexiloop: the decoration scene on the desktop (Appearance/Scene in shell.conf; see scene_spec.h).

#ifndef CUTEFISH_SHELL_SCENES_SCENES_H_
#define CUTEFISH_SHELL_SCENES_SCENES_H_

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/scenes/scene_spec.h"
#include "shell/shell.h"

namespace cutefish::shell {

class ShellWindow;
class SceneView;

class Scenes : public Component
{
public:
    explicit Scenes(Shell *shell);
    ~Scenes() override;

    // The scene's name, empty when none is shown.
    const std::string &current() const { return m_name; }
    const std::string &error() const { return m_error; }
    const scenes::ParticleField &field() const { return m_field; }
    double elapsed() const { return m_elapsed; }

private:
    void check();
    void apply(const std::string &name);
    void place();
    void tick();

    Shell *m_shell;
    std::unique_ptr<ShellWindow> m_window;
    SceneView *m_view = nullptr;
    base::Timer m_frame;
    base::Timer m_watch;
    std::string m_name;
    std::string m_error;
    scenes::ParticleField m_field;
    double m_elapsed = 0;
    std::chrono::steady_clock::time_point m_last;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace cutefish::shell

#endif
