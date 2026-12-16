// The App Store's window: Discover (search and categories), Installed and Updates.
#pragma once

#include "store.h"

#include "base/signal.h"
#include "ui/window.h"

#include <string>
#include <vector>

namespace cutefish::ui {
class Button;
class Label;
class ListView;
class SearchField;
}

class StoreWindow
{
public:
    enum class Page { Discover, Installed, Updates };

    explicit StoreWindow(store::Store& store);
    ~StoreWindow();

    cutefish::ui::Window& window() { return m_window; }
    void setPage(Page page);
    void setCategory(uint32_t bit);

private:
    class Root;
    struct Entry
    {
        const store::App* app = nullptr;
        const store::UpdateItem* update = nullptr;
    };

    void refill();
    void updateStatus();
    void bind(cutefish::ui::View* item, size_t row);
    void primary(size_t row);
    void secondary(size_t row);

    store::Store& m_store;
    cutefish::ui::Window m_window;
    Root* m_root = nullptr;
    Page m_page = Page::Discover;
    uint32_t m_category = 0;
    std::string m_query;
    std::vector<Entry> m_entries;
    std::vector<cutefish::base::Subscription> m_subscriptions;
    std::string m_error;
};
