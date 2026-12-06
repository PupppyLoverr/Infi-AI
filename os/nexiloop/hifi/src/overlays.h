// Hi-Fi: what floats over the page.
//
//  CommandBar   the one field: addresses, questions, open tabs, history, bookmarks, Hi-Fi's
//               pages and actions; also asks for a line of text (a new folder's name).
//  Switcher     Ctrl+Tab: the tabs most recently used, as pictures; released, it goes there.
//  CardStack    cards at the top right: a site's permission request, its alert/confirm/prompt,
//               and approvals for an agent's step (amounts, recipients, counts, a marked
//               picture, values that can be changed before allowing).
//  FindBar      find on the page.
//  Overlay      the hover preview of a tab, the link under the pointer, and toasts.
//  TakeoverBar  across the top of an agent space: what the agent does, Take over, Stop.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app.h"
#include "ui/text_field.h"
#include "ui/view.h"
#include "web_area.h"

namespace hifi {

class Browser;

// A text field that hands its arrow keys and Escape to its owner first.
class KeyField : public cutefish::ui::TextField
{
public:
    std::function<bool(const cutefish::ui::KeyEvent&)> onKey;
    bool keyPress(const cutefish::ui::KeyEvent& event) override
    {
        if (onKey && onKey(event))
            return true;
        return TextField::keyPress(event);
    }
};

// ---- the command bar ------------------------------------------------------------------------

class CommandBar : public cutefish::ui::View
{
public:
    explicit CommandBar(Browser* browser);

    void open(bool newTab, const std::string& text);
    void prompt(const std::string& title, const std::string& value, std::function<void(const std::string&)> done);
    void close();
    bool isOpen() const { return isVisible(); }

    struct Result
    {
        std::string kind;    // "go", "search", "ask", "tab", "history", "bookmark", "page", "action", "prompt"
        std::string title;
        std::string detail;
        std::string url;
        std::string action;
        std::string icon;
        int64_t tab = 0;
    };
    // What the text matches (shared with the tests).
    static std::vector<Result> results(const std::string& text, const Session& session, const std::string& space,
                                       const History& history, const Bookmarks& bookmarks, bool ai, bool isPrivate,
                                       int64_t current);

    bool acceptsPointer() const override { return true; }
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;

private:
    void update();
    void accept(size_t index, bool alternate);
    bool key(const cutefish::ui::KeyEvent& event);
    cutefish::ui::RectF card() const;
    int rowAt(cutefish::ui::PointF p) const;

    Browser* m_browser;
    KeyField* m_field;
    std::vector<Result> m_results;
    size_t m_selected = 0;
    int m_hover = -1;
    bool m_newTab = false;
    std::string m_promptTitle;
    std::function<void(const std::string&)> m_promptDone;
};

// ---- Ctrl+Tab ---------------------------------------------------------------------------------

class Switcher : public cutefish::ui::View
{
public:
    explicit Switcher(Browser* browser);
    void open(bool backwards);
    void step(bool backwards);
    void commit();
    void cancel();
    bool isOpen() const { return isVisible(); }

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }
    void paint(cutefish::ui::Painter& painter) override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    bool keyPress(const cutefish::ui::KeyEvent& event) override;
    bool keyRelease(const cutefish::ui::KeyEvent& event) override;

private:
    std::vector<cutefish::ui::RectF> cells() const;
    Browser* m_browser;
    std::vector<int64_t> m_tabs;
    size_t m_index = 0;
};

// ---- cards ------------------------------------------------------------------------------------

class CardStack : public cutefish::ui::View
{
public:
    explicit CardStack(Browser* browser);

    void addPermission(WebArea* web, const WebArea::Permission& p);
    void addDialog(WebArea* web, const WebArea::Dialog& d);
    void addReview(const std::shared_ptr<PendingReview>& r);
    void removeReview(uint64_t id);
    // A page that goes away takes its cards with it (they are answered "no").
    void dropPage(WebArea* web);
    bool empty() const { return m_cards.empty(); }
    // The height the stack needs at `width`.
    double stackHeight() const;

    bool acceptsPointer() const override { return true; }
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    void pointerLeave() override;

    static constexpr double kWidth = 380;

private:
    struct Button
    {
        std::string label;
        std::string id;   // "allow", "deny", "ok", "cancel", "takeover", "keep:N"
        bool primary = false;
        bool danger = false;
        cutefish::ui::RectF rect;
    };
    struct Card
    {
        uint64_t key = 0;
        std::string kind;       // "permission", "dialog", "review"
        std::string title, detail, origin, icon;
        WebArea* web = nullptr;
        std::function<void(bool allow, const std::string& value)> answer;  // permission, dialog
        std::shared_ptr<PendingReview> review;
        std::vector<std::pair<std::string, KeyField*>> fields;  // label -> editable value
        std::vector<std::pair<std::string, std::string>> values; // label -> fixed value
        std::vector<std::string> important;
        std::vector<bool> keep;  // important items the user keeps in the deletion
        cutefish::ui::Image picture;
        std::vector<Button> buttons;
        cutefish::ui::RectF rect;
        double height = 0;
    };
    void finish(size_t index, const std::string& button);
    void measure(Card& card, double width);

    Browser* m_browser;
    std::vector<Card> m_cards;
    uint64_t m_next = 1;
    std::string m_hoverButton;
    uint64_t m_hoverCard = 0;
};

// ---- find ---------------------------------------------------------------------------------------

class FindBar : public cutefish::ui::View
{
public:
    explicit FindBar(Browser* browser);
    void open();
    void close();
    bool isOpen() const { return isVisible(); }
    void next(bool backwards);
    bool acceptsPointer() const override { return true; }
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;

private:
    Browser* m_browser;
    KeyField* m_field;
};

// ---- hover preview, link status, toasts ------------------------------------------------------

class Overlay : public cutefish::ui::View
{
public:
    explicit Overlay(Browser* browser);
    ~Overlay() override;
    void preview(int64_t tab, double y);
    void link(const std::string& url);
    void toast(const std::string& text);
    void paint(cutefish::ui::Painter& painter) override;
    // Pointer events go through to the page.
    bool acceptsPointer() const override { return false; }

private:
    Browser* m_browser;
    int64_t m_previewTab = 0;
    double m_previewY = 0;
    std::string m_link;
    std::string m_toast;
    int m_toastTimer = -1;
};

// ---- an agent space's bar -------------------------------------------------------------------------

class TakeoverBar : public cutefish::ui::View
{
public:
    explicit TakeoverBar(Browser* browser);
    void setSpace(const std::string& space);
    const std::string& space() const { return m_space; }
    static constexpr double kHeight = 40;
    bool acceptsPointer() const override { return true; }
    void paint(cutefish::ui::Painter& painter) override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;

private:
    struct Hit
    {
        std::string id;
        cutefish::ui::RectF rect;
    };
    std::vector<Hit> buttons() const;
    Browser* m_browser;
    std::string m_space;
    std::string m_hover;
};

} // namespace hifi
