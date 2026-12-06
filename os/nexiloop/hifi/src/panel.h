// Hi-Fi: the side panel. One scrolling column of rows the browser fills in: the agent's
// conversation and its approval cards, the action log, history, bookmarks, and the settings.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "chrome.h"
#include "ui/text_field.h"
#include "ui/view.h"

namespace hifi {

struct PanelRow
{
    enum class Kind {
        Heading,   // title
        Text,      // a wrapped paragraph: title (who says it, may be empty) and body
        Item,      // title over sub; a click gives `id`; `value` is a word at the right (a button)
        Toggle,    // title, sub, on
        Choice,    // title and options, `selected` chosen
        Button,    // title, alone on its row; `danger` paints it red
        Approval,  // title (what), body (why), sub (the exact details); Deny and Approve
    };
    Kind kind = Kind::Text;
    std::string id;
    std::string title, sub, body, value;
    std::vector<std::string> options;
    int selected = 0;
    bool on = false;
    bool danger = false;
    bool dim = false;
};

class Panel : public cutefish::ui::View
{
public:
    Panel();
    void setLook(const Palette& palette, const Metrics& metrics, bool grain);
    void setTitle(std::string title);
    void setRows(std::vector<PanelRow> rows, bool keepScroll = true);
    void scrollToEnd();
    // The field at the foot (the agent's); hidden when the placeholder is empty.
    void setInput(const std::string& placeholder);
    cutefish::ui::TextField* input() const { return m_input; }

    // A row was used: its id, and which part ("" a click, "approve"/"deny", "value", or the
    // option's index for a Choice).
    std::function<void(const std::string& id, const std::string& part)> onRow;
    std::function<void(const std::string& text)> onInput;
    std::function<void()> onClose;

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;
    void hoverMove(const cutefish::ui::PointerEvent& event) override;
    void pointerLeave() override;
    bool scroll(const cutefish::ui::ScrollEvent& event) override;

private:
    struct Hit
    {
        cutefish::ui::RectF rect;
        std::string id, part;
    };
    double rowHeight(const PanelRow& row, double width) const;
    double bodyBottom() const;

    Palette m_palette;
    Metrics m_metrics;
    std::string m_title;
    std::vector<PanelRow> m_rows;
    std::vector<Hit> m_hits;
    cutefish::ui::TextField* m_input;
    bool m_hasInput = false, m_grain = false;
    bool m_toEnd = false;
    cutefish::ui::PointF m_hover {-1, -1};
    double m_scroll = 0, m_content = 0;
};

} // namespace hifi
