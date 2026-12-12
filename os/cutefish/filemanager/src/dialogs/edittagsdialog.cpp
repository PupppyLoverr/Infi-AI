// SPDX-License-Identifier: BSD-3-Clause

#include "dialogs/edittagsdialog.h"

#include "core/tags.h"

#include "base/event_loop.h"
#include "base/i18n.h"
#include "ui/dialog_window.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/cell_layout.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <memory>

namespace fm {

using cutefish::i18n::format;
using cutefish::i18n::tr;

namespace {

class EditTagsDialog : public std::enable_shared_from_this<EditTagsDialog>
{
public:
    EditTagsDialog(ui::Window* parent, std::vector<std::string> paths, std::function<void()> done)
        : m_paths(std::move(paths))
        , m_done(std::move(done))
    {
        // The tags every file carries.
        for (size_t i = 0; i < m_paths.size(); ++i) {
            const std::vector<std::string> own = tags::read(m_paths[i]);
            if (i == 0) {
                m_initial = own;
            } else {
                std::erase_if(m_initial, [&](const std::string& t) { return !tags::has(own, t); });
            }
        }
        m_dialog = std::make_unique<ui::DialogWindow>(parent, tr("Edit Tags"), 400);
        m_dialog->setCloseVisible(false);
        m_dialog->window()->setBackgroundColor(ui::ColorId::SecondBackground);
        m_dialog->window()->addShortcut(ui::NoModifier, ui::key::Escape, [this] { m_dialog->close(); });
        auto* content = m_dialog->setContent<Content>(this);
        m_field = content->field;
        m_dialog->onClosed = [this] {
            // Made anew each time; the dialog goes once the event is over.
            std::shared_ptr<EditTagsDialog> gone = std::move(m_self);
            base::EventLoop::current()->post([gone] {});
        };
    }

    void show(std::shared_ptr<EditTagsDialog> self)
    {
        m_self = std::move(self);
        m_dialog->show();
        m_field->setFocus();
        m_field->selectAll();
    }

    void accept()
    {
        const std::vector<std::string> wanted = tags::parse(m_field->text());
        for (const std::string& path : m_paths) {
            std::vector<std::string> own = tags::read(path);
            std::erase_if(own, [&](const std::string& t) { return tags::has(m_initial, t) && !tags::has(wanted, t); });
            for (const std::string& t : wanted) {
                if (!tags::has(own, t))
                    own.push_back(t);
            }
            tags::write(path, own);
        }
        if (m_done)
            m_done();
        m_dialog->close();
    }

    std::string initialText() const { return tags::format(m_initial); }
    std::string heading() const
    {
        if (m_paths.size() == 1) {
            const size_t slash = m_paths[0].find_last_of('/');
            const std::string name = slash == std::string::npos ? m_paths[0] : m_paths[0].substr(slash + 1);
            return format(tr("Tags for “{name}”"), {{"name", name}});
        }
        return format(tr("Tags for {count} items"), {{"count", std::to_string(m_paths.size())}});
    }

private:
    class Content : public ui::ColumnLayout
    {
    public:
        explicit Content(EditTagsDialog* dialog)
        {
            setSpacing(10);
            setPadding({0, 16, 0, 0});
            auto* title = addChild<ui::Label>(dialog->heading());
            title->setWeight(600);
            title->setElide(ui::Label::Elide::Middle);
            title->setLayoutHints({.fillWidth = true});
            field = addChild<ui::TextField>(dialog->initialText());
            field->setPlaceholder(tr("Tag names, separated by commas"));
            field->setSelectByMouse(true);
            field->setLayoutHints({.fillWidth = true});
            field->onAccepted = [dialog] { dialog->accept(); };
            auto* hint = addChild<ui::Label>(tr("Colours: Red, Orange, Yellow, Green, Blue, Purple, Gray. Any other name makes a new tag."));
            hint->setWrap(true);
            hint->setFontSize(11);
            hint->setColor(ui::ColorId::DisabledText);
            hint->setLayoutHints({.fillWidth = true});
            auto* actions = addChild<ui::RowLayout>();
            actions->setSpacing(8);
            ui::LayoutHints actionHints {.horizontalAlignment = ui::Alignment::End};
            actionHints.margins.top = 4;
            actions->setLayoutHints(actionHints);
            auto* cancel = actions->addChild<ui::DialogButton>(tr("Cancel"));
            cancel->onClicked = [dialog] { dialog->m_dialog->close(); };
            auto* ok = actions->addChild<ui::DialogButton>(tr("OK"), true);
            ok->onClicked = [dialog] { dialog->accept(); };
        }
        ui::TextField* field = nullptr;
    };

    std::vector<std::string> m_paths;
    std::vector<std::string> m_initial;
    std::function<void()> m_done;
    std::unique_ptr<ui::DialogWindow> m_dialog;
    ui::TextField* m_field = nullptr;
    std::shared_ptr<EditTagsDialog> m_self;
};

} // namespace

void showEditTagsDialog(ui::Window* parent, std::vector<std::string> paths, std::function<void()> done)
{
    if (paths.empty())
        return;
    auto dialog = std::make_shared<EditTagsDialog>(parent, std::move(paths), std::move(done));
    dialog->show(dialog);
}

} // namespace fm
