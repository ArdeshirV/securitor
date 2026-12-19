#include "app_controller.hpp"

using namespace securitor;

#include "securitor/core/document_search.hpp"
#include "securitor/infrastructure/benc_adapter.hpp"
#include "securitor/infrastructure/file_store.hpp"
#include "securitor/infrastructure/secnet_adapter.hpp"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace {

QString recentStorePath() {
    const QString dir = qEnvironmentVariable("SECURITOR_CONFIG_DIR");
    const QString base = dir.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
        : dir;
    return QDir(base).filePath("recent.tsv");
}

} // namespace

AppController::AppController(QObject *parent)
    : QObject(parent),
      settingsStore_(core::SettingsStore::defaultPath()),
      recentFiles_(50) {
    std::string err;
    core::Settings loaded;
    if (settingsStore_.load(&loaded, &err)) {
        settings_ = loaded;
    }
    std::string recentData;
    if (infrastructure::FileStore::readText(recentStorePath().toStdString(), &recentData)) {
        core::RecentFiles::deserialize(recentData, &recentFiles_, 50);
    }
}

void AppController::setTheme(const QString &v) {
    if (theme() == v) return;
    auto next = settings_;
    next.theme = v.toStdString();
    if (!next.validate()) {
        setStatus(tr("Invalid theme setting"));
        return;
    }
    settings_ = next;
    emit settingsChanged();
}

void AppController::setFontSize(int v) {
    if (settings_.fontSize == v) return;
    auto next = settings_;
    next.fontSize = v;
    if (!next.validate()) {
        setStatus(tr("Font size must be between 8 and 48"));
        return;
    }
    settings_ = next;
    emit settingsChanged();
}

void AppController::setWordWrap(bool v) {
    if (settings_.wordWrap == v) return;
    settings_.wordWrap = v;
    emit settingsChanged();
}

void AppController::setTabSize(int v) {
    if (settings_.tabSize == v) return;
    auto next = settings_;
    next.tabSize = v;
    if (!next.validate()) {
        setStatus(tr("Tab size must be between 1 and 16"));
        return;
    }
    settings_ = next;
    emit settingsChanged();
}

void AppController::setAutoLockMinutes(int v) {
    if (settings_.autoLockMinutes == v) return;
    auto next = settings_;
    next.autoLockMinutes = v;
    if (!next.validate()) {
        setStatus(tr("Auto-lock must be between 1 and 1440 minutes"));
        return;
    }
    settings_ = next;
    emit settingsChanged();
}

void AppController::setClipboardClearSeconds(int v) {
    if (settings_.clipboardClearSeconds == v) return;
    auto next = settings_;
    next.clipboardClearSeconds = v;
    if (!next.validate()) {
        setStatus(tr("Clipboard clear must be between 0 and 3600 seconds"));
        return;
    }
    settings_ = next;
    emit settingsChanged();
}

void AppController::setDocumentText(const QString &v) {
    document_.setContent(v.toStdString());
    emit documentChanged();
}

QString AppController::documentState() const {
    switch (document_.state()) {
    case core::DocumentState::Saved: return QStringLiteral("Saved");
    case core::DocumentState::Modified: return QStringLiteral("Modified");
    case core::DocumentState::Saving: return QStringLiteral("Saving");
    case core::DocumentState::Error: return QStringLiteral("Error");
    }
    return QStringLiteral("Unknown");
}

QVariantList AppController::recentFiles() const {
    QVariantList out;
    for (const auto &f : recentFiles_.entries()) {
        QVariantMap m;
        m["path"] = QString::fromStdString(f.path);
        m["type"] = QString::fromStdString(f.type);
        m["pinned"] = f.pinned;
        out.append(m);
    }
    return out;
}

QString AppController::bencStatus() const {
    auto c = infrastructure::BencAdapter::capabilities();
    return c.memoryApi == infrastructure::EncryptionAvailability::Available
        ? QStringLiteral("Available")
        : QStringLiteral("Unavailable (blocked)");
}

QString AppController::bencDetail() const {
    auto c = infrastructure::BencAdapter::capabilities();
    return QString::fromStdString(c.detail);
}

QString AppController::secnetStatus() const {
    auto s = infrastructure::SecnetAdapter::status();
    return QString::fromStdString(s.compiled ? "Linked (partial)" : "Not linked");
}

QString AppController::secnetDetail() const {
    auto s = infrastructure::SecnetAdapter::status();
    return QString::fromStdString(s.detail);
}

QString AppController::appVersion() const {
    return QString::fromLatin1(core::kAppVersion);
}

void AppController::setStatus(const QString &msg) {
    if (statusMessage_ == msg) return;
    statusMessage_ = msg;
    emit statusMessageChanged();
}

void AppController::persistSettings() {
    std::string err;
    if (!settingsStore_.save(settings_, &err)) {
        setStatus(tr("Failed to save settings: %1").arg(QString::fromStdString(err)));
    }
}

bool AppController::saveSettings() {
    std::string err;
    if (!settingsStore_.save(settings_, &err)) {
        setStatus(tr("Failed to save settings: %1").arg(QString::fromStdString(err)));
        return false;
    }
    setStatus(tr("Settings saved"));
    emit settingsChanged();
    return true;
}

bool AppController::openDocument(const QString &path) {
    const std::string p = path.toStdString();
    const auto ext = QFileInfo(path).suffix().toLower();
    if (ext != "txt" && ext != "md" && ext != "markdown" && ext != "rtf") {
        setStatus(tr("Unsupported document type: %1").arg(ext.isEmpty() ? tr("unknown") : ext));
        return false;
    }
    std::string data;
    std::string err;
    if (!infrastructure::FileStore::readText(p, &data, &err)) {
        document_.markError(err);
        setStatus(tr("Open failed: %1").arg(QString::fromStdString(err)));
        emit documentChanged();
        return false;
    }
    core::TextDocument doc(p);
    doc.setContent(data);
    doc.markSaved();
    document_ = std::move(doc);
    recentFiles_.add(p, ext.toUpper().toStdString());
    infrastructure::FileStore::writeTextAtomic(recentStorePath().toStdString(), recentFiles_.serialize());
    setStatus(tr("Opened %1").arg(path));
    emit documentChanged();
    emit recentFilesChanged();
    return true;
}

bool AppController::saveDocument() {
    if (document_.path().empty()) {
        setStatus(tr("No document path; use Save As"));
        return false;
    }
    return saveDocumentAs(QString::fromStdString(document_.path()));
}

bool AppController::saveDocumentAs(const QString &path) {
    if (path.isEmpty()) {
        setStatus(tr("No output path"));
        return false;
    }
    document_.markSaving();
    emit documentChanged();
    std::string err;
    const std::string p = path.toStdString();
    if (!infrastructure::FileStore::writeTextAtomic(p, document_.content(), &err)) {
        document_.markError(err);
        setStatus(tr("Save failed: %1").arg(QString::fromStdString(err)));
        emit documentChanged();
        return false;
    }
    core::TextDocument saved(p);
    saved.setContent(document_.content());
    saved.markSaved();
    document_ = std::move(saved);
    const auto ext = QFileInfo(path).suffix().toUpper().toStdString();
    recentFiles_.add(p, ext.empty() ? "TXT" : ext);
    infrastructure::FileStore::writeTextAtomic(recentStorePath().toStdString(), recentFiles_.serialize());
    setStatus(tr("Saved %1").arg(path));
    emit documentChanged();
    emit recentFilesChanged();
    return true;
}

void AppController::newDocument() {
    document_ = core::TextDocument();
    setStatus(tr("New document"));
    emit documentChanged();
}

bool AppController::findNext() {
    core::SearchOptions opts{searchCaseSensitive_, searchWholeWord_, searchRegex_};
    core::SearchRange range;
    std::string err;
    bool ok = core::DocumentSearch::find(document_.content(), searchQuery_.toStdString(),
                                         opts, 0, true, &range, &err);
    if (!ok) {
        setStatus(err.empty() ? tr("No match") : tr("Search error: %1").arg(QString::fromStdString(err)));
        return false;
    }
    setStatus(tr("Match at %1").arg(static_cast<qulonglong>(range.start)));
    return true;
}

bool AppController::findPrevious() {
    core::SearchOptions opts{searchCaseSensitive_, searchWholeWord_, searchRegex_};
    core::SearchRange range;
    std::string err;
    bool ok = core::DocumentSearch::find(document_.content(), searchQuery_.toStdString(),
                                         opts, document_.content().size(), false, &range, &err);
    if (!ok) {
        setStatus(err.empty() ? tr("No match") : tr("Search error: %1").arg(QString::fromStdString(err)));
        return false;
    }
    setStatus(tr("Match at %1").arg(static_cast<qulonglong>(range.start)));
    return true;
}

int AppController::replaceAll() {
    core::SearchOptions opts{searchCaseSensitive_, searchWholeWord_, searchRegex_};
    std::string text = document_.content();
    std::string err;
    size_t n = core::DocumentSearch::replaceAll(&text, searchQuery_.toStdString(),
                                                replaceText_.toStdString(), opts, &err);
    if (!err.empty()) {
        setStatus(tr("Replace error: %1").arg(QString::fromStdString(err)));
        return 0;
    }
    if (n > 0) {
        document_.setContent(text);
        emit documentChanged();
    }
    setStatus(tr("Replaced %1 occurrence(s)").arg(static_cast<qulonglong>(n)));
    return static_cast<int>(n);
}

void AppController::addRecentFile(const QString &path, const QString &type) {
    recentFiles_.add(path.toStdString(), type.toStdString());
    infrastructure::FileStore::writeTextAtomic(recentStorePath().toStdString(), recentFiles_.serialize());
    emit recentFilesChanged();
}

void AppController::removeRecentFile(const QString &path) {
    recentFiles_.remove(path.toStdString());
    infrastructure::FileStore::writeTextAtomic(recentStorePath().toStdString(), recentFiles_.serialize());
    emit recentFilesChanged();
}

bool AppController::togglePinRecentFile(const QString &path) {
    for (const auto &f : recentFiles_.entries()) {
        if (f.path == path.toStdString()) {
            recentFiles_.setPinned(f.path, !f.pinned);
            infrastructure::FileStore::writeTextAtomic(recentStorePath().toStdString(), recentFiles_.serialize());
            emit recentFilesChanged();
            return true;
        }
    }
    return false;
}

void AppController::clearRecentFiles() {
    recentFiles_.clear();
    infrastructure::FileStore::writeTextAtomic(recentStorePath().toStdString(), recentFiles_.serialize());
    emit recentFilesChanged();
}

QVariantList AppController::searchRecentFiles(const QString &query) {
    QVariantList out;
    for (const auto &f : recentFiles_.search(query.toStdString())) {
        QVariantMap m;
        m["path"] = QString::fromStdString(f.path);
        m["type"] = QString::fromStdString(f.type);
        m["pinned"] = f.pinned;
        out.append(m);
    }
    return out;
}
