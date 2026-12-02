// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "core/lister.h"
#include "core/standardfolders.h"
#include "core/tags.h"

#include "base/event_loop.h"

#include "base/application_bundle.h"
#include "base/desktop_entry.h"
#include "base/file.h"

#include "cutefish/files/file_system_url.h"


namespace fm {

std::string DirectoryLister::localPathForUrl(const std::string& url)
{
    if (url.starts_with('/'))
        return cleanPath(url);
    const files::Url parsed(url);
    if (parsed.isLocalFile())
        return cleanPath(parsed.toLocalFile());
    if (parsed.scheme() == "trash") {
        try {
            return files::FileSystemUrl(parsed).localPath();
        } catch (...) {
            return {};
        }
    }
    return {};
}

FileItem DirectoryLister::snapshot(const files::FileItem& item)
{
    FileItem result;
    if (item.isNull())
        return result;
    result.url = item.url().toString();
    result.path = item.localPath();
    result.name = item.name();
    const std::string text = item.text();
    if (text != result.name)
        result.displayName = text;
    result.mimeType = item.mimetype();
    result.iconName = item.iconName();
    result.typeDescription = item.typeDescription();
    if (const files::Url target = item.targetUrl(); !target.isEmpty())
        result.targetUrl = target.toString();
    result.originalPath = item.originalPath();
    result.deletionTime = item.deletionTime().value_or(0);
    result.size = item.size();
    result.modified = item.time(files::FileItem::ModificationTime).value_or(0);
    result.accessed = item.time(files::FileItem::AccessTime).value_or(0);
    result.created = item.time(files::FileItem::CreationTime).value_or(0);
    result.isBundle = item.isDir() && result.mimeType == base::bundle::kType;
    result.isDir = item.isDir() && !result.isBundle;
    result.isFile = item.isFile();
    result.isLink = item.isLink();
    result.isHidden = item.isHidden();
    result.isWritable = item.isWritable();
    if (!result.path.empty())
        result.tags = tags::read(result.path);
    return result;
}

FileItem DirectoryLister::makeItem(const std::string& path)
{
    files::FileItem item(files::Url::fromLocalFile(path));
    item.prepareMetadata();
    return snapshot(item);
}

DirectoryLister::DirectoryLister()
{
    // A launcher shows under its own name and icon, an application bundle
    // under its folder's name.
    m_lister.setItemPreparer([](files::FileItem& item) {
        if (item.isDir() && !base::bundle::bundlePath(item.localPath()).empty()) {
            if (const auto bundle = base::bundle::read(item.localPath(), {})) {
                item.setMimeType(base::bundle::kType);
                item.setIconName(bundle->icon.empty() ? kBundleIconFallback : bundle->icon);
            }
            return;
        }
        if (!item.isDesktopFile() || !item.isFile())
            return;
        const auto contents = base::file::read(item.localPath());
        if (!contents)
            return;
        if (const auto entry = base::DesktopEntry::parse(item.name(), item.localPath(), *contents)) {
            item.setDisplayName(entry->name);
            if (!entry->icon.empty())
                item.setIconName(entry->icon);
        }
    });

    m_subscriptions.push_back(m_lister.started.connect([this] {
        started.emit();
    }));
    m_subscriptions.push_back(m_lister.completed.connect([this] {
        m_rootItem = snapshot(m_lister.rootItem());
        completed.emit();
    }));
    m_subscriptions.push_back(m_lister.canceled.connect([this] {
        canceled.emit();
    }));
    m_subscriptions.push_back(m_lister.error.connect([this](const std::string& message) {
        error.emit(message);
    }));
    m_subscriptions.push_back(m_lister.itemsChanged.connect([this] {
        m_rootItem = snapshot(m_lister.rootItem());
        itemsChanged.emit();
    }));
    m_subscriptions.push_back(m_lister.directoryChanged.connect([this] {
        directoryChanged.emit();
    }));
}

DirectoryLister::~DirectoryLister() = default;

void DirectoryLister::openUrl(const std::string& url)
{
    m_rootItem = {};
    if (tags::isTagUrl(url)) {
        m_lister.stop();
        m_tag = tags::tagOfUrl(url);
        m_tagUrl = url;
        listTag();
        return;
    }
    m_tag.clear();
    m_tagUrl.clear();
    m_tagItems.clear();
    m_lister.openUrl(files::Url(url));
}

// nexiloop: a tag's "folder" is every file under Home carrying it, found now.
void DirectoryLister::listTag()
{
    std::weak_ptr<bool> alive = m_alive;
    base::EventLoop::current()->post([this, alive] {
        if (alive.expired() || m_tag.empty())
            return;
        started.emit();
        const char* home = getenv("HOME");
        files::FileItemList items;
        for (const std::string& path : tags::find(home ? home : "/", m_tag)) {
            files::FileItem item(files::Url::fromLocalFile(path));
            item.prepareMetadata();
            items.push_back(std::move(item));
        }
        m_tagItems = std::move(items);
        directoryChanged.emit();
        itemsChanged.emit();
        completed.emit();
    });
}

void DirectoryLister::search(const std::string& rootUrl, const std::string& text)
{
    m_tag.clear();
    m_tagUrl.clear();
    m_tagItems.clear();
    m_lister.search(files::Url(rootUrl), text);
}

void DirectoryLister::refresh()
{
    if (!m_tag.empty()) {
        listTag();
        return;
    }
    m_lister.updateDirectory(m_lister.url());
}

} // namespace fm
