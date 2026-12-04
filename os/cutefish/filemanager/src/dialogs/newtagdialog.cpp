// SPDX-License-Identifier: BSD-3-Clause

#include "dialogs/newtagdialog.h"

#include "core/tags.h"

#include "base/i18n.h"
#include "base/strings.h"
#include "ui/cell_layout.h"
#include "ui/dialog_window.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/window.h"

namespace fm {

using cutefish::i18n::tr;

std::string NewTagDialog::problemWith(const std::string& raw)
{
    const std::string name(base::strings::trimmed(raw));
    if (name.empty())
        return tr("Type a name for the tag.");
    if (name.find(',') != std::string::npos || name.find('\n') != std::string::npos)
        return tr("A tag name cannot hold a comma.");
    if (tags::isColor(name))
        return tr("That is a colour tag already.");
    return {};
}

class NewTagDialog::Content : public ui::ColumnLayout
{
public:
    explicit Content(NewTagDialog* dialog)
        : m_dialog(dialog)
    {
        setSpacing(12);
        setPadding({0, 16, 0, 0});
        field = addChild<ui::TextField>();
        field->setPlaceholder(tr("Tag name"));
        field->setLayoutHints({.fillWidth = true});
        field->onAccepted = [this] { accept(); };
        field->onTextChanged = [this] { update(); };
        problem = addChild<ui::Label>();
        problem->setFontSize(12);
        problem->setColor(ui::ColorId::DisabledText);

        auto* actions = addChild<ui::RowLayout>();
        actions->setSpacing(8);
        ui::LayoutHints actionHints {.horizontalAlignment = ui::Alignment::End};
        actionHints.margins.top = 4;
        actions->setLayoutHints(actionHints);
        auto* cancel = actions->addChild<ui::DialogButton>(tr("Cancel"));
        cancel->onClicked = [this] { m_dialog->m_dialog->close(); };
        add = actions->addChild<ui::DialogButton>(tr("Add Tag"), true);
        add->onClicked = [this] { accept(); };
        update();
    }

    void update()
    {
        const std::string why = problemWith(field->text());
        // Nothing typed yet is not a mistake to point out.
        problem->setText(base::strings::trimmed(field->text()).empty() ? std::string() : why);
        problem->setVisible(!problem->text().empty());
        add->setEnabled(why.empty());
        requestLayout();
    }

    void accept()
    {
        if (!problemWith(field->text()).empty())
            return;
        const std::string name(base::strings::trimmed(field->text()));
        auto accepted = m_dialog->onAccepted;
        m_dialog->m_dialog->close();
        if (accepted)
            accepted(name);
    }

    ui::TextField* field;
    ui::Label* problem;
    ui::DialogButton* add;

private:
    NewTagDialog* m_dialog;
};

NewTagDialog::NewTagDialog(ui::Window* parent)
{
    m_dialog = std::make_unique<ui::DialogWindow>(parent, tr("New Tag"), 360);
    m_dialog->setCloseVisible(false);
    auto* content = m_dialog->setContent<Content>(this);
    m_dialog->onClosed = [this] {
        if (onDone)
            onDone();
    };
    m_dialog->window()->setBackgroundColor(ui::ColorId::SecondBackground);
    m_dialog->window()->addShortcut(ui::NoModifier, ui::key::Escape, [this] { m_dialog->close(); });
    m_field = content->field;
}

NewTagDialog::~NewTagDialog() = default;

void NewTagDialog::show()
{
    m_dialog->show();
    m_field->setFocus();
}

} // namespace fm
