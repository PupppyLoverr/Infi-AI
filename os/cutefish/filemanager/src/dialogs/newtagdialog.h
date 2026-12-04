// SPDX-License-Identifier: BSD-3-Clause
// nexiloop (P5): asks for the name of a new tag. The name joins the named tags of the sidebar
// (tags::remember) and is given to the files it was asked for.
#pragma once

#include "core/common.h"

#include <functional>
#include <memory>
#include <string>

namespace cutefish::ui {
class DialogWindow;
class TextField;
class Window;
}

namespace fm {

class NewTagDialog
{
public:
    explicit NewTagDialog(ui::Window* parent);
    ~NewTagDialog();

    void show();
    // With the name typed, after the dialog closed by Add or Enter.
    std::function<void(const std::string& name)> onAccepted;
    // After it closed, either way.
    std::function<void()> onDone;

    // Why a name cannot be a tag ("" when it can): empty, a colour, a comma or a line break.
    static std::string problemWith(const std::string& name);

private:
    class Content;

    std::unique_ptr<ui::DialogWindow> m_dialog;
    ui::TextField* m_field = nullptr;
};

} // namespace fm
