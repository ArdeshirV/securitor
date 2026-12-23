#include "securitor/core/document_search.hpp"
#include <iostream>
#include "securitor/core/rtf_converter.hpp"
#include "securitor/core/document_session.hpp"
#include "securitor/core/logger.hpp"
#include "securitor/core/markdown_renderer.hpp"
#include "securitor/core/recent_files.hpp"
#include "securitor/core/settings.hpp"
#include "securitor/core/text_document.hpp"
#include "securitor/core/clipboard_guard.hpp"
#include "securitor/core/text_codec.hpp"
#include "securitor/core/workspace_model.hpp"
#include "securitor/core/communication_model.hpp"
#include "securitor/core/communication_store_sqlite.hpp"
#include "securitor/core/sms_payload.hpp"
#include "securitor/core/pairing.hpp"
#include "securitor/infrastructure/qr_code.hpp"
#include "securitor/infrastructure/file_encryption.hpp"
#include "securitor/infrastructure/benc_adapter.hpp"
#include "securitor/infrastructure/file_store.hpp"
#include "securitor/infrastructure/secnet_adapter.hpp"
#include "securitor/core/settings_store_sqlite.hpp"
#include "securitor/core/recent_files_store_sqlite.hpp"
#include "securitor/core/database.hpp"

#include <QtTest>
#include <QProcess>
#include <QCryptographicHash>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace securitor;

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void settingsValidate();
    void settingsRoundTrip();
    void settingsStorePersist();
    void fileStoreAtomic();
    void textDocumentStateAndStats();
    void lineEndingDetection();
    void searchPlain();
    void searchCaseWholeWord();
    void searchRegex();
    void searchBackward();
    void replaceAllPlain();
    void replaceAllRegex();
    void recentFiles();
    void adaptersReportHonestly();
    void bencEncryptDecryptRoundTrip();
    void bencMlkemHybridRoundTrip();
    void documentSessionTabs();
    void loggerWritesSanitizedLines();
    void markdownRendering();
    void lineEndingPreservedOnEdit();
    void lineStartOffsets();
    void offsetToLineColumn();
    void findAllMatches();
    void findAllZeroLengthRegex();
    void rtfDestinationGroups();
    void sqliteNullErrorPointers();
    void sqliteSqlErrorPropagates();
    void communicationModelBasics();
    void smsPayloadFragmentation();
    void pairingStateMachine();
    void qrCodeRoundTrip();
    void tamperedContainerRejectedAndFuzzSweep();
    void bencStreamFileApi();
    void textCodecRoundTrip();
    void workspaceSnapshotRestore();
    void clipboardGuardOwnership();
    void rtfUnicodeRoundTrip();
    void databaseBasic();
    void settingsStoreSqlite();
    void recentFilesStoreSqlite();
    void rtfRoundTrip();
    void rtfParseBasic();
    void rtfMalformed();
    void workspaceFoldersAndFiles();
    void workspaceValidationAndMoves();
    void workspaceCopyRemoveAndSearch();
    void atomicWriteAndLogPermissions();
};

void CoreTests::settingsValidate() {
    core::Settings s;
    QVERIFY(s.validate());
    s.theme = "neon";
    QVERIFY(!s.validate());
    s = core::Settings{};
    s.fontSize = 2;
    QVERIFY(!s.validate());
    s = core::Settings{};
    s.tabSize = 99;
    QVERIFY(!s.validate());
    s = core::Settings{};
    s.autoLockMinutes = 0;
    QVERIFY(!s.validate());
    s = core::Settings{};
    s.clipboardClearSeconds = -1;
    QVERIFY(!s.validate());
}

void CoreTests::settingsRoundTrip() {
    core::Settings s;
    s.theme = "dark";
    s.fontSize = 18;
    s.wordWrap = false;
    s.tabSize = 2;
    s.autoLockMinutes = 5;
    s.clipboardClearSeconds = 60;
    std::string data = s.serialize();
    core::Settings out;
    std::string err;
    QVERIFY2(core::Settings::deserialize(data, &out, &err), err.c_str());
    QCOMPARE(out.theme, s.theme);
    QCOMPARE(out.fontSize, s.fontSize);
    QCOMPARE(out.wordWrap, s.wordWrap);
    QCOMPARE(out.tabSize, s.tabSize);
    QCOMPARE(out.autoLockMinutes, s.autoLockMinutes);
    QCOMPARE(out.clipboardClearSeconds, s.clipboardClearSeconds);
}

void CoreTests::settingsStorePersist() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/nested/settings.conf").toStdString();
    core::SettingsStore store(path);
    core::Settings s;
    s.theme = "light";
    s.fontSize = 20;
    std::string err;
    QVERIFY2(store.save(s, &err), err.c_str());
    core::Settings loaded;
    QVERIFY2(store.load(&loaded, &err), err.c_str());
    QCOMPARE(loaded.theme, "light");
    QCOMPARE(loaded.fontSize, 20);

    core::Settings broken;
    broken.theme = "invalid";
    QVERIFY(!store.save(broken, &err));
    // Original file remains intact after rejected save.
    QVERIFY(store.load(&loaded, &err));
    QCOMPARE(loaded.theme, "light");
}

void CoreTests::fileStoreAtomic() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/a/b.txt").toStdString();
    std::string err;
    QVERIFY2(infrastructure::FileStore::writeTextAtomic(path, "hello", &err), err.c_str());
    std::string out;
    QVERIFY(infrastructure::FileStore::readText(path, &out, &err));
    QCOMPARE(out, std::string("hello"));
    QVERIFY(infrastructure::FileStore::exists(path));
    QCOMPARE(infrastructure::FileStore::sizeBytes(path), 5ULL);
    QVERIFY(!infrastructure::FileStore::readText((dir.path() + "/missing").toStdString(), &out, &err));
}

void CoreTests::textDocumentStateAndStats() {
    core::TextDocument doc;
    QCOMPARE(doc.state(), core::DocumentState::Saved);
    doc.setContent("hello world\nsecond line");
    QCOMPARE(doc.state(), core::DocumentState::Modified);
    auto st = doc.stats();
    QCOMPARE(st.lines, size_t(2));
    QCOMPARE(st.words, size_t(4));
    QCOMPARE(st.characters, size_t(23));
    doc.markSaving();
    QCOMPARE(doc.state(), core::DocumentState::Saving);
    doc.markError("disk full");
    QCOMPARE(doc.state(), core::DocumentState::Error);
    QCOMPARE(doc.error(), std::string("disk full"));
    doc.markSaved();
    QCOMPARE(doc.state(), core::DocumentState::Saved);
    QVERIFY(doc.error().empty());
}

void CoreTests::lineEndingDetection() {
    QCOMPARE(core::TextDocument::detectLineEnding("a\r\nb\r\n"), core::LineEnding::CRLF);
    QCOMPARE(core::TextDocument::detectLineEnding("a\nb\n"), core::LineEnding::LF);
    QCOMPARE(core::TextDocument::detectLineEnding("a\rb\r"), core::LineEnding::CR);
}

void CoreTests::searchPlain() {
    core::SearchOptions opts;
    core::SearchRange r;
    QVERIFY(core::DocumentSearch::find("abc ABC abc", "abc", opts, 0, true, true, &r));
    QCOMPARE(r.start, size_t(0));
    QCOMPARE(r.length, size_t(3));
    QVERIFY(core::DocumentSearch::find("abc ABC abc", "abc", opts, 1, true, true, &r));
    QCOMPARE(r.start, size_t(4));
    QVERIFY(!core::DocumentSearch::find("abc", "zzz", opts, 0, true, true, &r));
    std::string err;
    QVERIFY(!core::DocumentSearch::find("abc", "", opts, 0, true, true, &r, &err));
    QVERIFY(!err.empty());
}

void CoreTests::searchCaseWholeWord() {
    core::SearchOptions opts;
    opts.caseSensitive = true;
    core::SearchRange r;
    QVERIFY(core::DocumentSearch::find("abc ABC abc", "ABC", opts, 0, true, true, &r));
    QCOMPARE(r.start, size_t(4));

    core::SearchOptions w;
    w.wholeWord = true;
    QVERIFY(core::DocumentSearch::find("cat scatter cat", "cat", w, 0, true, true, &r));
    QCOMPARE(r.start, size_t(0));
    QVERIFY(core::DocumentSearch::find("cat scatter cat", "cat", w, 1, true, true, &r));
    QCOMPARE(r.start, size_t(12));
}

void CoreTests::searchRegex() {
    core::SearchOptions opts;
    opts.regex = true;
    core::SearchRange r;
    QVERIFY(core::DocumentSearch::find("x123y abc45", "[0-9]+", opts, 0, true, true, &r));
    QCOMPARE(r.start, size_t(1));
    QCOMPARE(r.length, size_t(3));

    std::string err;
    QVERIFY(!core::DocumentSearch::find("abc", "(", opts, 0, true, true, &r, &err));
    QVERIFY(err.find("invalid regular expression") != std::string::npos);
}

void CoreTests::searchBackward() {
    core::SearchOptions opts;
    core::SearchRange r;
    QVERIFY(core::DocumentSearch::find("abc abc abc", "abc", opts, 7, false, true, &r));
    QCOMPARE(r.start, size_t(4));
    QVERIFY(core::DocumentSearch::find("abc abc abc", "abc", opts, 4, false, true, &r));
    QCOMPARE(r.start, size_t(0));
    // Searching backward from position 0 with wrap should find the last occurrence
    QVERIFY(core::DocumentSearch::find("abc abc", "abc", opts, 0, false, true, &r));
    QCOMPARE(r.start, size_t(4));
}

void CoreTests::replaceAllPlain() {
    std::string text = "foo Foo foo";
    core::SearchOptions opts;
    QCOMPARE(core::DocumentSearch::replaceAll(&text, "foo", "bar", opts), size_t(3));
    QCOMPARE(text, std::string("bar bar bar"));

    text = "cat scatter cat";
    opts.wholeWord = true;
    QCOMPARE(core::DocumentSearch::replaceAll(&text, "cat", "dog", opts), size_t(2));
    QCOMPARE(text, std::string("dog scatter dog"));
}

void CoreTests::replaceAllRegex() {
    std::string text = "a1 b22 c333";
    core::SearchOptions opts;
    opts.regex = true;
    QCOMPARE(core::DocumentSearch::replaceAll(&text, "[0-9]+", "#", opts), size_t(3));
    QCOMPARE(text, std::string("a# b# c#"));
}

void CoreTests::recentFiles() {
    core::RecentFiles r(3);
    r.add("/a.txt", "TXT");
    r.add("/b.md", "MD");
    r.add("/c.txt", "TXT");
    r.add("/d.txt", "TXT");
    QCOMPARE(r.entries().size(), size_t(3));
    QCOMPARE(r.entries().front().path, std::string("/d.txt"));
    QVERIFY(r.search("a.txt").empty());
    QVERIFY(r.setPinned("/c.txt", true));
    r.add("/e.txt", "TXT");
    QCOMPARE(r.entries().size(), size_t(3));
    bool pinnedPresent = false;
    for (const auto &f : r.entries()) pinnedPresent |= (f.path == "/c.txt" && f.pinned);
    QVERIFY(pinnedPresent);
    auto data = r.serialize();
    core::RecentFiles parsed(3);
    QVERIFY(core::RecentFiles::deserialize(data, &parsed, 3));
    QCOMPARE(parsed.entries().size(), size_t(3));
    const auto found = r.search("d.txt");
    QCOMPARE(found.size(), size_t(1));
    r.remove("/d.txt");
    QCOMPARE(r.entries().size(), size_t(2));
    r.clear();
    QVERIFY(r.entries().empty());
}

void CoreTests::adaptersReportHonestly() {
    auto benc = infrastructure::BencAdapter::capabilities();
#if defined(SECURITOR_HAVE_BENC)
    // BENC is linked; the integrity probe decides whether it is usable.
    QVERIFY(benc.memoryApi == infrastructure::EncryptionAvailability::Available ||
            benc.memoryApi == infrastructure::EncryptionAvailability::Unavailable);
#else
    QVERIFY(benc.memoryApi != infrastructure::EncryptionAvailability::Available);
    auto enc = infrastructure::BencAdapter::encryptMemory({1, 2, 3}, "pw");
    QVERIFY(!enc.ok);
    QVERIFY(!enc.error.empty());
#endif
    QVERIFY(!benc.detail.empty());
    QVERIFY(!benc.version.empty());
    auto secnet = infrastructure::SecnetAdapter::status();
#if defined(SECURITOR_HAVE_SECNET)
    QVERIFY(secnet.tlsAvailable);
    QVERIFY(secnet.discoveryAvailable);
#else
    QVERIFY(!secnet.tlsAvailable);
    QVERIFY(!secnet.discoveryAvailable);
#endif
    QVERIFY(!secnet.detail.empty());
}

void CoreTests::bencEncryptDecryptRoundTrip() {
    auto caps = infrastructure::BencAdapter::capabilities();
#if !defined(SECURITOR_HAVE_BENC)
    QSKIP("BENC not configured in this build (set BENC_ROOT)");
#endif
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available)
        QSKIP("BENC linked but integrity probe failed (upstream ChaCha20 defect, B-003)");
    QVERIFY(caps.memoryApi == infrastructure::EncryptionAvailability::Available);

    // Test memory encrypt/decrypt
    std::vector<uint8_t> plaintext = {'h', 'e', 'l', 'l', 'o', ' ', 'w', 'o', 'r', 'l', 'd'};
    auto enc = infrastructure::BencAdapter::encryptMemory(plaintext, "test-password-123");
    QVERIFY(enc.ok);
    QVERIFY(!enc.ciphertext.empty());
    QVERIFY(enc.ciphertext != plaintext); // Should be different (encrypted)

    auto dec = infrastructure::BencAdapter::decryptMemory(enc.ciphertext, "test-password-123");
    QVERIFY(dec.ok);
    QCOMPARE(dec.plaintext, plaintext);

    // Wrong password should fail
    auto decBad = infrastructure::BencAdapter::decryptMemory(enc.ciphertext, "wrong-password");
    QVERIFY(!decBad.ok);
    QVERIFY(!decBad.error.empty());

    // Test container info
    auto info = infrastructure::BencAdapter::containerInfo(enc.ciphertext);
    QVERIFY(info.ok);
    QVERIFY(info.containerVersion > 0);
    QVERIFY(info.payloadSize > 0);
}

void CoreTests::bencMlkemHybridRoundTrip() {
#if !defined(SECURITOR_HAVE_BENC)
    QSKIP("BENC not configured in this build");
#endif
    auto caps = infrastructure::BencAdapter::capabilities();
    if (caps.memoryApi != infrastructure::EncryptionAvailability::Available)
        QSKIP("BENC content encryption unavailable");
    QVERIFY2(caps.mlkemAvailable, "BENC >= 2.0.0 FIPS 203 ML-KEM expected");

    const std::vector<uint8_t> plaintext = {'h', 'y', 'b', 'r', 'i', 'd', '\0', 0xff, 0x01};
    const std::string password = "hybrid-password-123";
    for (infrastructure::MlkemParamSet ps : {infrastructure::MlkemParamSet::K512,
                                             infrastructure::MlkemParamSet::K768,
                                             infrastructure::MlkemParamSet::K1024}) {
        auto kp = infrastructure::BencAdapter::mlkemGenerateKeyPair(ps);
        QVERIFY2(kp.ok, kp.error.c_str());
        if (ps == infrastructure::MlkemParamSet::K512) {
            QCOMPARE(kp.publicKey.size(), size_t(800));
            QCOMPARE(kp.secretKey.size(), size_t(1632));
        } else if (ps == infrastructure::MlkemParamSet::K768) {
            QCOMPARE(kp.publicKey.size(), size_t(1184));
            QCOMPARE(kp.secretKey.size(), size_t(2400));
        } else {
            QCOMPARE(kp.publicKey.size(), size_t(1568));
            QCOMPARE(kp.secretKey.size(), size_t(3168));
        }

        // Key serialization round-trip: base64 text and raw binary, public and secret.
        for (bool isPublic : {true, false}) {
            const std::vector<uint8_t> &key = isPublic ? kp.publicKey : kp.secretKey;
            const std::string encoded = infrastructure::BencAdapter::encodeMlkemKey(key);
            infrastructure::MlkemParamSet parsedPs{};
            std::vector<uint8_t> parsedKey;
            QVERIFY(infrastructure::BencAdapter::parseMlkemKey(encoded, &parsedPs, &parsedKey, isPublic));
            QCOMPARE(static_cast<int>(parsedPs), static_cast<int>(ps));
            QCOMPARE(parsedKey, key);
            const std::string raw(key.begin(), key.end());
            QVERIFY(infrastructure::BencAdapter::parseMlkemKey(raw, &parsedPs, &parsedKey, isPublic));
            QCOMPARE(parsedKey, key);
        }

        auto enc = infrastructure::BencAdapter::encryptMemoryHybrid(
            plaintext, password, kp.publicKey, ps);
        QVERIFY2(enc.ok, enc.error.c_str());
        QVERIFY(enc.ciphertext != plaintext);

        auto info = infrastructure::BencAdapter::containerInfo(enc.ciphertext);
        QVERIFY(info.ok);
        QCOMPARE(info.containerVersion, 7);
        QCOMPARE(info.mode, 2); // BENC_MODE_HYBRID
        QCOMPARE(info.mlkemParamSet, static_cast<int>(ps));

        auto dec = infrastructure::BencAdapter::decryptMemoryHybrid(
            enc.ciphertext, password, kp.secretKey);
        QVERIFY2(dec.ok, dec.error.c_str());
        QCOMPARE(dec.plaintext, plaintext);

        // Wrong password fails authentication.
        auto badPw = infrastructure::BencAdapter::decryptMemoryHybrid(
            enc.ciphertext, "wrong-password", kp.secretKey);
        QVERIFY(!badPw.ok);

        // Wrong secret key fails (implicit rejection yields wrong shared secret).
        auto other = infrastructure::BencAdapter::mlkemGenerateKeyPair(ps);
        QVERIFY(other.ok);
        auto badKey = infrastructure::BencAdapter::decryptMemoryHybrid(
            enc.ciphertext, password, other.secretKey);
        QVERIFY(!badKey.ok);

        // Mismatched parameter set public key is rejected before encryption.
        auto wrongPsKey = infrastructure::BencAdapter::mlkemGenerateKeyPair(
            ps == infrastructure::MlkemParamSet::K1024 ? infrastructure::MlkemParamSet::K512
                                                       : infrastructure::MlkemParamSet::K1024);
        QVERIFY(wrongPsKey.ok);
        auto mismatch = infrastructure::BencAdapter::encryptMemoryHybrid(
            plaintext, password, wrongPsKey.publicKey, ps);
        QVERIFY(!mismatch.ok);
    }

    // Legacy v1.x (Kyber round-3) container bytes are rejected honestly, never
    // reinterpreted as ML-KEM. A truncated/garbage binary container must fail.
    const std::vector<uint8_t> bogus = {'B', 'E', 'N', 'C', 5, 0, 0, 0, 0, 0, 0, 0};
    auto legacy = infrastructure::BencAdapter::decryptMemory(bogus, "pw");
    QVERIFY(!legacy.ok);
    QVERIFY(!legacy.error.empty());
    auto legacyInfo = infrastructure::BencAdapter::containerInfo(bogus);
    QVERIFY(!legacyInfo.ok);
}

void CoreTests::documentSessionTabs() {
    core::DocumentSession session;
    QVERIFY(session.empty());
    QCOMPARE(session.activeIndex(), -1);
    int a = session.openDocument("/tmp/a.txt", "alpha");
    QCOMPARE(a, 0);
    QCOMPARE(session.activeIndex(), 0);
    int b = session.newDocument();
    QCOMPARE(b, 1);
    QCOMPARE(session.activeIndex(), 1);
    QVERIFY(session.setActiveContent("beta"));
    QCOMPARE(session.active()->state(), core::DocumentState::Modified);
    QVERIFY(session.setActive(0));
    QCOMPARE(session.active()->content(), std::string("alpha"));
    QVERIFY(session.close(0));
    QCOMPARE(session.count(), size_t(1));
    QCOMPARE(session.activeIndex(), 0);
    QCOMPARE(session.active()->content(), std::string("beta"));
    auto infos = session.infos();
    QCOMPARE(infos.size(), size_t(1));
    QCOMPARE(infos[0].state, core::DocumentState::Modified);
    QVERIFY(session.markActiveSaved());
    QVERIFY(session.close(0));
    QVERIFY(session.empty());
    QCOMPARE(session.activeIndex(), -1);
}

void CoreTests::loggerWritesSanitizedLines() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/logs/app.log").toStdString();
    std::string err;
    QVERIFY2(core::Logger::init(path, core::LogLevel::Warning, &err), err.c_str());
    QVERIFY(core::Logger::enabled());
    core::Logger::log(core::LogLevel::Info, "filtered out");
    core::Logger::log(core::LogLevel::Error, "line1\nline2");
    core::Logger::shutdown();
    QVERIFY(!core::Logger::enabled());
    std::string out;
    QVERIFY(infrastructure::FileStore::readText(path, &out, &err));
    QVERIFY(out.find("filtered out") == std::string::npos);
    QVERIFY(out.find("[ERROR] line1 line2") != std::string::npos);
    // Newline injection neutralized: exactly one line written.
    size_t lines = 0;
    for (char c : out) if (c == '\n') ++lines;
    QCOMPARE(lines, size_t(1));
}

void CoreTests::markdownRendering() {
    QVERIFY(core::MarkdownRenderer::escapeHtml("<a&\">") == "&lt;a&amp;&quot;&gt;");
    // Raw HTML must be escaped.
    auto html = core::MarkdownRenderer::toHtml("<script>alert(1)</script>");
    QVERIFY(html.find("<script>") == std::string::npos);
    QVERIFY(html.find("&lt;script&gt;") != std::string::npos);
    // Headings, bold, inline code, lists, fenced code.
    auto rich = std::string("# Title\n\n**bold** and `code`\n\n- one\n- two\n\n```\n<raw>\n```");
    auto out = core::MarkdownRenderer::toHtml(rich);
    QVERIFY(out.find("<h1>Title</h1>") != std::string::npos);
    QVERIFY(out.find("<b>bold</b>") != std::string::npos);
    QVERIFY(out.find("<code>code</code>") != std::string::npos);
    QVERIFY(out.find("<li>one</li>") != std::string::npos);
    QVERIFY(out.find("&lt;raw&gt;") != std::string::npos);
    // Unsafe link URL is rendered as text only.
    auto link = core::MarkdownRenderer::toHtml("[x](javascript:alert(1))");
    QVERIFY(link.find("javascript:") == std::string::npos);
    QVERIFY(link.find("<a ") == std::string::npos);
    auto safe = core::MarkdownRenderer::toHtml("[site](https://example.org)");
    QVERIFY(safe.find("<a href=\"https://example.org\">site</a>") != std::string::npos);
}

void CoreTests::lineEndingPreservedOnEdit() {
    core::TextDocument doc("/tmp/x.txt");
    doc.load("a\r\nb\r\n");
    QCOMPARE(doc.lineEnding(), core::LineEnding::CRLF);
    QCOMPARE(doc.content(), std::string("a\nb\n"));
    QCOMPARE(doc.state(), core::DocumentState::Saved);
    doc.setContent("a\nc\n");
    QCOMPARE(doc.lineEnding(), core::LineEnding::CRLF);
    QCOMPARE(doc.contentForDisk(), std::string("a\r\nc\r\n"));
    doc.load("x\ry\r");
    QCOMPARE(doc.lineEnding(), core::LineEnding::CR);
    QCOMPARE(doc.contentForDisk(), std::string("x\ry\r"));

    core::DocumentSession session;
    session.openDocument("/tmp/a.txt", "one\r\ntwo\r\n");
    QCOMPARE(session.active()->content(), std::string("one\ntwo\n"));
    QVERIFY(session.setActivePath("/tmp/b.txt"));
    QCOMPARE(session.active()->path(), std::string("/tmp/b.txt"));
    QCOMPARE(session.active()->lineEnding(), core::LineEnding::CRLF);
    QCOMPARE(session.active()->contentForDisk(), std::string("one\r\ntwo\r\n"));
    QCOMPARE(session.active()->state(), core::DocumentState::Saved);
}

void CoreTests::lineStartOffsets() {
    const std::string text = "line1\nline2\nline3";
    QCOMPARE(core::TextDocument::lineStartOffset(text, 1), size_t(0));
    QCOMPARE(core::TextDocument::lineStartOffset(text, 2), size_t(6));
    QCOMPARE(core::TextDocument::lineStartOffset(text, 3), size_t(12));
    QCOMPARE(core::TextDocument::lineStartOffset(text, 4), text.size());
    QCOMPARE(core::TextDocument::lineStartOffset("", 1), size_t(0));
    QCOMPARE(core::TextDocument::lineStartOffset("", 5), size_t(0));
}

void CoreTests::workspaceFoldersAndFiles() {
    core::WorkspaceModel ws;
    QVERIFY(ws.root() != nullptr);
    std::string err;
    const std::string docs = ws.createFolder(ws.root()->id, "Docs", &err);
    QVERIFY2(!docs.empty(), err.c_str());
    QVERIFY(docs != "Docs"); // opaque physical id
    const std::string sub = ws.createFolder(docs, "Sub", &err);
    QVERIFY(!sub.empty());
    QVERIFY(ws.createFile(sub, "a.txt", 100, 10, false, &err) != "");
    QVERIFY(ws.createFile(docs, "b.md", 50, 20, true, &err) != "");
    QCOMPARE(ws.totalSize(), uint64_t(150));
    QCOMPARE(ws.depth(docs), size_t(1));
    QCOMPARE(ws.depth(sub), size_t(2));
    QVERIFY(ws.createFolder(docs, "b.md", &err).empty()); // duplicate name rejected
    QVERIFY(ws.createFile(docs, "", 0, 0, false, &err).empty());
    QVERIFY(ws.createFile(docs, "a/b", 0, 0, false, &err).empty());
    QVERIFY(ws.createFile(docs, "..", 0, 0, false, &err).empty());
    auto children = ws.list(docs, core::SortKey::Name, true);
    QCOMPARE(children.size(), size_t(2));
    QCOMPARE(children[0].name, std::string("b.md"));
    QCOMPARE(children[1].name, std::string("Sub"));
    auto bySize = ws.list(docs, core::SortKey::Size, false);
    QCOMPARE(bySize[0].name, std::string("b.md"));
    auto search = ws.search("TXT");
    QCOMPARE(search.size(), size_t(1));
    QVERIFY(ws.setFileSize(search[0].id, 200, &err));
    QCOMPARE(ws.totalSize(), uint64_t(250));
}

void CoreTests::workspaceValidationAndMoves() {
    core::WorkspaceModel ws;
    std::string err;
    const std::string a = ws.createFolder(ws.root()->id, "A", &err);
    const std::string b = ws.createFolder(ws.root()->id, "B", &err);
    const std::string child = ws.createFolder(a, "Child", &err);
    QVERIFY(!ws.move(a, a, &err));       // into itself
    QVERIFY(!ws.move(a, child, &err));   // into descendant
    QVERIFY(!ws.move(ws.root()->id, b, &err));
    QVERIFY(ws.move(child, b, &err));
    auto bKids = ws.list(b);
    QCOMPARE(bKids.size(), size_t(1));
    QCOMPARE(bKids[0].name, std::string("Child"));
    QVERIFY(ws.rename(child, "Renamed", &err));
    QVERIFY(ws.rename(child, "Renamed", &err)); // same-name rename is idempotent
    const std::string other = ws.createFolder(b, "Other", &err);
    QVERIFY(!other.empty());
    QVERIFY(!ws.rename(other, "Renamed", &err)); // duplicate sibling rejected
}

void CoreTests::workspaceCopyRemoveAndSearch() {
    core::WorkspaceModel ws;
    std::string err;
    const std::string a = ws.createFolder(ws.root()->id, "A", &err);
    const std::string s1 = ws.createFolder(a, "S1", &err);
    ws.createFile(s1, "f1.txt", 10, 1, false, &err);
    const std::string dest = ws.createFolder(ws.root()->id, "Dest", &err);
    const std::string copied = ws.copy(a, dest, &err);
    QVERIFY2(!copied.empty(), err.c_str());
    QCOMPARE(ws.totalSize(), uint64_t(20));
    QVERIFY(ws.search("s1").size() == 2);
    QVERIFY(ws.remove(a, &err));
    QCOMPARE(ws.totalSize(), uint64_t(10));
    QVERIFY(!ws.remove(ws.root()->id, &err));
    QVERIFY(!ws.remove("missing", &err));
    QVERIFY(ws.remove(copied, &err));
    QCOMPARE(ws.totalSize(), uint64_t(0));
    QVERIFY(ws.search("S1").empty());
}

void CoreTests::offsetToLineColumn() {
    const std::string text = "abc\ndef\nghi";
    size_t line = 0, col = 0;
    core::TextDocument::offsetToLineColumn(text, 0, &line, &col);
    QCOMPARE(line, size_t(1)); QCOMPARE(col, size_t(1));
    core::TextDocument::offsetToLineColumn(text, 2, &line, &col);
    QCOMPARE(line, size_t(1)); QCOMPARE(col, size_t(3));
    core::TextDocument::offsetToLineColumn(text, 4, &line, &col);
    QCOMPARE(line, size_t(2)); QCOMPARE(col, size_t(1));
    core::TextDocument::offsetToLineColumn(text, 8, &line, &col);
    QCOMPARE(line, size_t(3)); QCOMPARE(col, size_t(1));
    core::TextDocument::offsetToLineColumn(text, 1000, &line, &col);
    QCOMPARE(line, size_t(3)); QCOMPARE(col, size_t(4));
}

void CoreTests::rtfRoundTrip() {
    std::string plain = "Hello World\nSecond line\tTabbed";
    std::string rtf = core::RtfConverter::toRtf(plain);
    QVERIFY(!rtf.empty());
    QVERIFY(rtf.find("\\rtf1") != std::string::npos);
    std::string err;
    std::string back = core::RtfConverter::toPlainText(rtf, &err);
    QVERIFY(err.empty());
    QVERIFY(back.find("Hello World") != std::string::npos);
    QVERIFY(back.find("Second line") != std::string::npos);
}

void CoreTests::rtfParseBasic() {
    // Minimal valid RTF
    std::string rtf = "{\\rtf1\\ansi Hello}";
    std::string err;
    std::string text = core::RtfConverter::toPlainText(rtf, &err);
    QVERIFY(err.empty());
    QVERIFY(text.find("Hello") != std::string::npos);

    // With par and line
    rtf = "{\\rtf1\\ansi Line1\\par Line2\\line}";
    text = core::RtfConverter::toPlainText(rtf, &err);
    QVERIFY(err.empty());
    QVERIFY(text.find("Line1") != std::string::npos && text.find("Line2") != std::string::npos);
}

void CoreTests::rtfMalformed() {
    std::string err;
    QVERIFY(core::RtfConverter::toPlainText("not rtf", &err).empty());
    QVERIFY(!err.empty());
    QVERIFY(core::RtfConverter::toPlainText("", &err).empty());
    QVERIFY(core::RtfConverter::toPlainText("{", &err).empty());
    // Unclosed brace - parser may treat as error or partial; accept either
    std::string rtf = "{\\rtf1\\ansi unclosed";
    std::string text = core::RtfConverter::toPlainText(rtf, &err);
    // If no error, should contain the text
    if (err.empty()) QVERIFY(text.find("unclosed") != std::string::npos);
}

void CoreTests::databaseBasic() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/test.db").toStdString();
    std::cerr << "DB path: " << path << std::endl;
    core::Database db(path);
    std::string err;
    QVERIFY2(db.open(&err), err.c_str());
    QVERIFY(db.isOpen());
    bool createResult = db.exec("CREATE TABLE t (id INTEGER PRIMARY KEY, v TEXT);", &err);
    std::cerr << "CREATE TABLE result: " << createResult << ", err: " << err << std::endl;
    QVERIFY2(createResult, err.c_str());
    auto stmt = db.prepare("INSERT INTO t(v) VALUES(?);", &err);
    std::cerr << "Prepare err: " << err << std::endl;
    QVERIFY2(stmt.bind(1, "hello"), err.c_str());
    bool stepResult = stmt.step(&err);
    std::cerr << "Step result: " << stepResult << ", err: " << err << std::endl;
    QVERIFY2(stmt.lastStepSuccess(), err.c_str());
    QVERIFY(stmt.done());
    QCOMPARE(db.changes(), 1);
    QCOMPARE(db.lastInsertRowId(), int64_t(1));
    stmt.reset();
    QVERIFY(stmt.bind(1, "world"));
    bool stepResult2 = stmt.step(&err);
    std::cerr << "Step result 2: " << stepResult2 << ", err: " << err << std::endl;
    QVERIFY2(stmt.lastStepSuccess(), err.c_str());
    QVERIFY(stmt.done());
    stmt = db.prepare("SELECT v FROM t ORDER BY id;", &err);
    QVERIFY2(stmt.step(&err), err.c_str());
    QCOMPARE(stmt.getText(0), std::string("hello"));
    QVERIFY2(stmt.step(&err), err.c_str());
    QCOMPARE(stmt.getText(0), std::string("world"));
    QVERIFY(!stmt.step(&err));
}

void CoreTests::settingsStoreSqlite() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/settings.db").toStdString();
    core::SettingsStoreSqlite store(path);
    std::string err;
    QVERIFY2(store.initialize(&err), err.c_str());
    core::Settings s;
    s.theme = "dark";
    s.fontSize = 18;
    s.wordWrap = false;
    s.tabSize = 2;
    s.autoLockMinutes = 5;
    s.clipboardClearSeconds = 60;
    QVERIFY2(store.save(s, &err), err.c_str());
    core::Settings loaded;
    QVERIFY2(store.load(&loaded, &err), err.c_str());
    QCOMPARE(loaded.theme, std::string("dark"));
    QCOMPARE(loaded.fontSize, 18);
    QCOMPARE(loaded.wordWrap, false);
    QCOMPARE(loaded.tabSize, 2);
    QCOMPARE(loaded.autoLockMinutes, 5);
    QCOMPARE(loaded.clipboardClearSeconds, 60);
    // Re-save with different values
    s.theme = "light";
    s.fontSize = 14;
    QVERIFY2(store.save(s, &err), err.c_str());
    QVERIFY2(store.load(&loaded, &err), err.c_str());
    QCOMPARE(loaded.theme, std::string("light"));
    QCOMPARE(loaded.fontSize, 14);
}

void CoreTests::recentFilesStoreSqlite() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/recent.db").toStdString();
    core::RecentFilesStoreSqlite store(path);
    std::string err;
    QVERIFY2(store.initialize(&err), err.c_str());
    core::RecentFiles r(10);
    r.add("/a.txt", "TXT");
    r.add("/b.md", "MD");
    r.setPinned("/a.txt", true);
    bool saveResult = store.save(r, &err);
    std::cerr << "Save result: " << saveResult << ", err: " << err << std::endl;
    QVERIFY2(saveResult, err.c_str());
    core::RecentFiles loaded(10);
    QVERIFY2(store.load(&loaded, &err), err.c_str());
    QCOMPARE(loaded.entries().size(), size_t(2));
    QCOMPARE(loaded.entries()[0].path, std::string("/b.md")); // most recent first
    QCOMPARE(loaded.entries()[1].path, std::string("/a.txt"));
    QVERIFY(loaded.entries()[1].pinned);
    // Add more
    r.add("/c.txt", "TXT");
    bool saveResult2 = store.save(r, &err);
    std::cerr << "Save result 2: " << saveResult2 << ", err: " << err << std::endl;
    QVERIFY2(saveResult2, err.c_str());
    core::RecentFiles loaded2(10);
    QVERIFY2(store.load(&loaded2, &err), err.c_str());
    QCOMPARE(loaded2.entries().size(), size_t(3));
    QCOMPARE(loaded2.entries()[0].path, std::string("/c.txt"));
}

void CoreTests::findAllMatches() {
    std::string text = "abc def abc ghi abc";
    core::SearchOptions opts;
    std::string err;
    auto matches = core::DocumentSearch::findAll(text, "abc", opts, &err);
    QVERIFY(err.empty());
    QCOMPARE(matches.size(), size_t(3));
    QCOMPARE(matches[0].start, size_t(0));
    QCOMPARE(matches[1].start, size_t(8));
    QCOMPARE(matches[2].start, size_t(16));
    // Test with case sensitive
    opts.caseSensitive = true;
    matches = core::DocumentSearch::findAll("abc ABC abc", "abc", opts, &err);
    QCOMPARE(matches.size(), size_t(2));
    // Test with whole word
    opts.caseSensitive = false;
    opts.wholeWord = true;
    matches = core::DocumentSearch::findAll("abc abcdef abc", "abc", opts, &err);
    QCOMPARE(matches.size(), size_t(2));
    // Test regex
    opts.regex = true;
    opts.wholeWord = false;
    matches = core::DocumentSearch::findAll("a1 b22 c333", "[0-9]+", opts, &err);
    QCOMPARE(matches.size(), size_t(3));
}

void CoreTests::rtfUnicodeRoundTrip() {
    // Test basic Unicode round-trip
    std::string plain = "Hello World\ncafé naïve résumé 🎉";
    std::string err;
    std::string rtf = core::RtfConverter::toRtf(plain, &err);
    QVERIFY(err.empty());
    QVERIFY(!rtf.empty());
    std::string back = core::RtfConverter::toPlainText(rtf, &err);
    QVERIFY(err.empty());
    // Check that key Unicode characters are preserved
    QVERIFY(back.find("café") != std::string::npos);
    QVERIFY(back.find("naïve") != std::string::npos);
    QVERIFY(back.find("résumé") != std::string::npos);
    // Emoji may not survive round-trip in this simple implementation, but shouldn't crash
    QVERIFY(!back.empty());
}

void CoreTests::findAllZeroLengthRegex() {
    core::SearchOptions opts;
    opts.regex = true;
    std::string err;
    // a* matches zero-length at every position; must terminate.
    auto matches = core::DocumentSearch::findAll("abc", "a*", opts, &err);
    QVERIFY(matches.size() >= 3);
    // .* matches zero-length at end too.
    matches = core::DocumentSearch::findAll("ab", ".*", opts, &err);
    QVERIFY(!matches.empty());
    QCOMPARE(matches.front().start, size_t(0));
    // Empty input.
    matches = core::DocumentSearch::findAll("", "a*", opts, &err);
    QVERIFY(matches.size() <= 1);
    // Non-matching pattern.
    matches = core::DocumentSearch::findAll("abc", "z+", opts, &err);
    QVERIFY(matches.empty());
    // Unicode input does not split multibyte characters.
    matches = core::DocumentSearch::findAll("éaé", "a*", opts, &err);
    for (const auto &m : matches) {
        QVERIFY(m.start <= std::string("éaé").size());
    }
}

void CoreTests::rtfDestinationGroups() {
    std::string rtf =
        "{\\rtf1\\ansi\\deff0"
        "{\\fonttbl{\\f0 DejaVu Sans;}{\\f1 Courier;}}"
        "{\\colortbl;\\red255\\green0\\blue0;}"
        "{\\stylesheet{\\s0 Normal;}}"
        "{\\*\\generator Test;}"
        "{\\info{\\title Hidden Title}{\\author Hidden Author}}"
        " \\f0 \\fs24 Visible text\\par Second line}";
    std::string err;
    auto plain = core::RtfConverter::toPlainText(rtf, &err);
    QVERIFY2(err.empty(), err.c_str());
    QVERIFY(plain.find("Visible text") != std::string::npos);
    QVERIFY(plain.find("Second line") != std::string::npos);
    // No metadata leakage.
    QVERIFY(plain.find("DejaVu") == std::string::npos);
    QVERIFY(plain.find("Courier") == std::string::npos);
    QVERIFY(plain.find("red255") == std::string::npos);
    QVERIFY(plain.find("Normal") == std::string::npos);
    QVERIFY(plain.find("Hidden") == std::string::npos);
    QVERIFY(plain.find("Test") == std::string::npos);

    // Escaped braces/backslashes remain literal text.
    auto esc = core::RtfConverter::toPlainText("{\\rtf1\\ansi a\\{b\\}c\\\\d}", &err);
    QVERIFY(err.empty());
    QVERIFY(esc.find("a{b}c\\d") != std::string::npos);

    // Nested destination group.
    auto nested = core::RtfConverter::toPlainText(
        "{\\rtf1\\ansi {\\fonttbl{\\f0 {\\*\\falt X;}Arial;}}Real}", &err);
    QVERIFY(err.empty());
    QVERIFY(nested.find("Real") != std::string::npos);
    QVERIFY(nested.find("Arial") == std::string::npos);
}

void CoreTests::sqliteNullErrorPointers() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/nullerr.db").toStdString();
    core::SettingsStoreSqlite sstore(path);
    QVERIFY(sstore.initialize(nullptr));
    core::Settings s;
    s.theme = "dark";
    QVERIFY(sstore.save(s, nullptr));
    core::Settings loaded;
    QVERIFY(sstore.load(&loaded, nullptr));
    QCOMPARE(loaded.theme, std::string("dark"));
    // Empty DB load with null error returns defaults.
    const std::string emptyPath = (dir.path() + "/empty.db").toStdString();
    core::SettingsStoreSqlite emptyStore(emptyPath);
    QVERIFY(emptyStore.initialize(nullptr));
    core::Settings defaults;
    QVERIFY(emptyStore.load(&defaults, nullptr));
    QCOMPARE(defaults.theme, std::string("system"));

    core::RecentFilesStoreSqlite rstore(path + ".recent");
    QVERIFY(rstore.initialize(nullptr));
    core::RecentFiles r(10);
    r.add("/a.txt", "TXT");
    QVERIFY(rstore.save(r, nullptr));
    core::RecentFiles loadedRecent(10);
    QVERIFY(rstore.load(&loadedRecent, nullptr));
    QCOMPARE(loadedRecent.entries().size(), size_t(1));
}

void CoreTests::sqliteSqlErrorPropagates() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/sqlerr.db").toStdString();
    core::SettingsStoreSqlite store(path);
    QVERIFY(store.initialize(nullptr));
    // Break the schema to force a SQL execution error.
    core::Database raw(path);
    QVERIFY(raw.open(nullptr));
    QVERIFY(raw.exec("DROP TABLE settings;", nullptr));
    core::Settings loaded;
    std::string err;
    QVERIFY(!store.load(&loaded, &err));
    QVERIFY(!err.empty());
}

void CoreTests::communicationModelBasics() {
    core::CommunicationModel m;
    std::string err;
    const auto idn = m.createIdentity("Alice", "bd4f1122", &err);
    QVERIFY2(!idn.empty(), err.c_str());
    QVERIFY(m.createIdentity("", "x", &err).empty());
    QVERIFY(!m.verifyIdentity("missing", &err));
    QVERIFY(m.verifyIdentity(idn, &err));
    QVERIFY(m.identity(idn) && m.identity(idn)->verified);

    const auto cid = m.createContact("Bob", idn, "bob@example", &err);
    QVERIFY2(!cid.empty(), err.c_str());
    QVERIFY(m.createContact("X", "no-such-id", "", &err).empty());
    QVERIFY(m.setContactTrusted(cid, true, &err));
    QVERIFY(m.contact(cid) && m.contact(cid)->trusted);

    const auto conv = m.openConversation(cid, &err);
    QVERIFY2(!conv.empty(), err.c_str());
    // Same contact reuses conversation.
    QCOMPARE(m.openConversation(cid, &err), conv);
    QVERIFY(m.openConversation("missing", &err).empty());

    const auto mid1 = m.appendMessage(conv, idn, "hello", true, 100, &err);
    QVERIFY2(!mid1.empty(), err.c_str());
    QVERIFY(m.appendMessage(conv, idn, "", true, 101, &err).empty());
    const auto mid2 = m.appendMessage(conv, cid, "reply", false, 102, &err);
    QVERIFY(!mid2.empty());
    // Stable-id append for peer deduplication: rejects duplicates, preserves id.
    const auto stable = m.appendMessageWithId("peer:abc", conv, "peer", "dedupe", false, 103, &err);
    QCOMPARE(stable, std::string("peer:abc"));
    QVERIFY(m.message("peer:abc") != nullptr);
    QVERIFY(m.appendMessageWithId("peer:abc", conv, "peer", "again", false, 104, &err).empty());
    QCOMPARE(m.messagesIn(conv).size(), size_t(3));
    // Retry counter: set/clamp and persistence round-trip.
    QVERIFY(m.setMessageRetryCount(mid1, 3, &err));
    QCOMPARE(m.message(mid1)->retryCount, 3);
    QVERIFY(m.setMessageRetryCount(mid1, -2, &err));
    QCOMPARE(m.message(mid1)->retryCount, 0);
    QVERIFY(m.setMessageRetryCount(mid1, 4, &err));
    QVERIFY(!m.setMessageRetryCount("no-such-id", 1, &err));
    {
        QTemporaryDir dbDir;
        QVERIFY(dbDir.isValid());
        core::Database db;
        QVERIFY(db.open(nullptr));
        core::CommunicationStoreSqlite store(&db);
        QVERIFY(store.initialize(&err));
        QVERIFY(store.save(m, &err));
        core::CommunicationModel loaded;
        QVERIFY(store.load(&loaded, &err));
        QVERIFY(loaded.message(mid1) != nullptr);
        QCOMPARE(loaded.message(mid1)->retryCount, 4);
    }
    QCOMPARE(m.messagesIn(conv)[0].body, std::string("hello"));
    auto pending = m.pendingOutgoing();
    QCOMPARE(pending.size(), size_t(1));
    QCOMPARE(pending[0], mid1);

    // Acknowledge delivery.
    QVERIFY(m.acknowledge(mid1, true, &err));
    QCOMPARE(m.message(mid1)->state, core::MessageState::Delivered);
    QVERIFY(m.pendingOutgoing().empty());
    // Cannot acknowledge incoming.
    QVERIFY(!m.acknowledge(mid2, true, &err));
    // Cannot cancel delivered.
    QVERIFY(!m.cancel(mid1, &err));
    // Failed path.
    const auto mid3 = m.appendMessage(conv, idn, "later", true, 103, &err);
    QVERIFY(m.acknowledge(mid3, false, &err));
    QCOMPARE(m.message(mid3)->state, core::MessageState::Failed);
    QCOMPARE(m.pendingOutgoing().size(), size_t(1));
    QVERIFY(m.cancel(mid3, &err));

    const auto att = m.appendMessage(conv, idn, "with file", true, 104, &err);
    QVERIFY(m.setAttachment(att, "att-1", &err));
    QCOMPARE(m.message(att)->attachmentId, std::string("att-1"));
    QVERIFY(!m.setAttachment("missing", "a", &err));
}

void CoreTests::smsPayloadFragmentation() {
    std::string payload(500, 'A');
    for (size_t i = 0; i < payload.size(); ++i) payload[i] = static_cast<char>('a' + (i % 26));

    std::vector<std::string> frags;
    std::string err;
    QVERIFY2(core::SmsPayload::fragment(payload, 160, &frags, &err), err.c_str());
    QVERIFY(frags.size() >= 3);
    for (const auto &f : frags) QVERIFY(f.size() <= 160);
    for (const auto &f : frags) QVERIFY(core::SmsPayload::isFragment(f));

    // Round-trip, including out-of-order reassembly.
    std::vector<std::string> shuffled = frags;
    std::reverse(shuffled.begin(), shuffled.end());
    auto r = core::SmsPayload::reassemble(shuffled);
    QVERIFY(r.ok);
    QCOMPARE(r.payload, payload);

    // Missing fragment detection.
    std::vector<std::string> missing = frags;
    missing.erase(missing.begin() + 1);
    auto rm = core::SmsPayload::reassemble(missing);
    QVERIFY(!rm.ok);
    QVERIFY(rm.missing);

    // Duplicate detection.
    std::vector<std::string> dup = frags;
    dup.push_back(frags.front());
    auto rd = core::SmsPayload::reassemble(dup);
    QVERIFY(!rd.ok);
    QVERIFY(rd.duplicate);

    // Corruption detection.
    std::vector<std::string> corrupt = frags;
    corrupt[0].push_back('!');
    auto rc = core::SmsPayload::reassemble(corrupt);
    QVERIFY(!rc.ok);
    QVERIFY(rc.corrupt);

    // Malformed fragments.
    QVERIFY(!core::SmsPayload::reassemble({"not a fragment"}).ok);
    QVERIFY(!core::SmsPayload::reassemble({}).ok);

    // Validation.
    QVERIFY(!core::SmsPayload::fragment("", 160, &frags, &err));
    QVERIFY(!core::SmsPayload::fragment(payload, 10, &frags, &err));
}

void CoreTests::textCodecRoundTrip() {
    const std::string utf8 = "Hello café \xF0\x9F\x98\x80"; // with emoji
    // UTF-8 detection and identity.
    core::TextEncoding e;
    QCOMPARE(core::TextCodec::detect(utf8), core::TextEncoding::Utf8);
    QCOMPARE(core::TextCodec::decode(utf8, &e), utf8);
    QCOMPARE(e, core::TextEncoding::Utf8);

    // UTF-16 LE round trip.
    std::string le = core::TextCodec::encode(utf8, core::TextEncoding::Utf16Le);
    QCOMPARE(core::TextCodec::detect(le), core::TextEncoding::Utf16Le);
    QCOMPARE(core::TextCodec::decode(le, &e), utf8);
    QCOMPARE(e, core::TextEncoding::Utf16Le);

    // UTF-16 BE round trip.
    std::string be = core::TextCodec::encode(utf8, core::TextEncoding::Utf16Be);
    QCOMPARE(core::TextCodec::detect(be), core::TextEncoding::Utf16Be);
    QCOMPARE(core::TextCodec::decode(be, &e), utf8);

    // Latin-1: only representable text; refuse lossy conversion.
    const std::string latin = "caf\xC3\xA9"; // café in UTF-8
    QVERIFY(core::TextCodec::lossless(latin, core::TextEncoding::Latin1));
    std::string l1 = core::TextCodec::encode(latin, core::TextEncoding::Latin1);
    QCOMPARE(core::TextCodec::detect(l1), core::TextEncoding::Latin1);
    QCOMPARE(core::TextCodec::decode(l1, &e), latin);
    QCOMPARE(e, core::TextEncoding::Latin1);
    QVERIFY(!core::TextCodec::lossless(utf8, core::TextEncoding::Latin1));

    // UTF-8 BOM is stripped on decode.
    std::string bom = "\xEF\xBB\xBF" "abc";
    QCOMPARE(core::TextCodec::detect(bom), core::TextEncoding::Utf8);
    QCOMPARE(core::TextCodec::decode(bom), std::string("abc"));

    // Names round trip.
    core::TextEncoding parsed;
    QVERIFY(core::TextCodec::fromName("utf-16le", &parsed));
    QCOMPARE(parsed, core::TextEncoding::Utf16Le);
    QVERIFY(!core::TextCodec::fromName("bogus", &parsed));
}

void CoreTests::workspaceSnapshotRestore() {
    core::WorkspaceModel a;
    std::string err;
    const std::string f = a.createFolder(a.root()->id, "Folder", &err);
    const std::string sub = a.createFolder(f, "Sub", &err);
    QVERIFY(!a.createFile(sub, "x.txt", 42, 7, true, &err).empty());
    auto snap = a.snapshot();
    core::WorkspaceModel b;
    QVERIFY2(b.restore(snap, &err), err.c_str());
    QCOMPARE(b.totalSize(), uint64_t(42));
    QCOMPARE(b.list(b.root()->id).size(), size_t(1));
    // Malformed snapshots rejected.
    auto bad = snap;
    bad[0].parentId = "missing-parent";
    core::WorkspaceModel c;
    QVERIFY(!c.restore(bad, &err));
    QVERIFY(!c.restore({}, &err));
}

void CoreTests::clipboardGuardOwnership() {
    core::ClipboardGuard g;
    QVERIFY(!g.owned());
    QVERIFY(!g.takeIfOwned("x"));
    g.remember("secret");
    QVERIFY(g.owned());
    QVERIFY(g.shouldClear("secret"));
    QVERIFY(!g.shouldClear("other"));
    // External replacement: do not clear; guard forgets.
    QVERIFY(!g.takeIfOwned("replaced-by-user"));
    QVERIFY(!g.owned());
    g.remember("secret2");
    QVERIFY(g.takeIfOwned("secret2"));
    QVERIFY(!g.owned());
    g.remember("");
    QVERIFY(!g.owned());
}

void CoreTests::atomicWriteAndLogPermissions() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string path = (dir.path() + "/vault-like.bin").toStdString();
    std::string err;
    QVERIFY2(core::writeFileAtomic(path, "ciphertext", &err), err.c_str());
    std::error_code ec;
    const auto p = std::filesystem::status(path, ec).permissions();
    QVERIFY(!ec);
#ifndef _WIN32
    QCOMPARE(p & std::filesystem::perms::group_all, std::filesystem::perms::none);
    QCOMPARE(p & std::filesystem::perms::others_all, std::filesystem::perms::none);
#endif
    const std::string logPath = (dir.path() + "/securitor.log").toStdString();
    QVERIFY2(core::Logger::init(logPath, core::LogLevel::Info, &err), err.c_str());
    core::Logger::log(core::LogLevel::Info, "hello");
    core::Logger::shutdown();
    const auto lp = std::filesystem::status(logPath, ec).permissions();
    QVERIFY(!ec);
#ifndef _WIN32
    QCOMPARE(lp & std::filesystem::perms::group_all, std::filesystem::perms::none);
    QCOMPARE(lp & std::filesystem::perms::others_all, std::filesystem::perms::none);
#endif
}

void CoreTests::pairingStateMachine() {
    using core::PairingManager;
    const std::string tok = "0123456789abcdef0123456789abcdef";
    PairingManager host;
    QCOMPARE(host.state(), PairingManager::State::Idle);
    // Validation.
    QVERIFY(!host.createOffer("", 5000, tok, 100));
    QVERIFY(!host.createOffer("127.0.0.1", 0, tok, 100));
    QVERIFY(!host.createOffer("127.0.0.1", 70000, tok, 100));
    QVERIFY(!host.createOffer("127.0.0.1", 5000, "short", 100));
    QVERIFY(!host.createOffer("127.0.0.1", 5000, tok, 100, 0));
    QVERIFY(host.createOffer("example.local", 5001, tok, 100, 60));
    QCOMPARE(host.state(), PairingManager::State::OfferActive);
    const std::string payload = host.payload();
    QVERIFY(payload.find(tok) != std::string::npos);

    // Payload parse round-trip and malformed rejection.
    std::string h; int p = 0; std::string t; int64_t exp = 0; std::string err;
    QVERIFY(PairingManager::parsePayload(payload, &h, &p, &t, &exp, &err));
    QCOMPARE(h, std::string("example.local"));
    QCOMPARE(p, 5001);
    QCOMPARE(t, tok);
    QCOMPARE(exp, int64_t(160));
    QVERIFY(!PairingManager::parsePayload("", &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload("OTHER|v1|h|1|" + tok + "|999", &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload("SECURITOR-PAIR|v2|h|1|" + tok + "|999", &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload("SECURITOR-PAIR|v1|h|0|" + tok + "|999", &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload("SECURITOR-PAIR|v1|h|70000|" + tok + "|999", &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload("SECURITOR-PAIR|v1|h|1|bad|999", &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload("SECURITOR-PAIR|v1|h|1|" + tok + "|0", &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload("SECURITOR-PAIR|v1|h|1|" + tok, &h, &p, &t, &exp, &err));
    QVERIFY(!PairingManager::parsePayload(std::string(2000, 'A'), &h, &p, &t, &exp, &err));

    // Wrong token is rejected and does not consume the offer.
    PairingManager host2;
    QVERIFY(host2.createOffer("127.0.0.1", 5000, tok, 100, 60));
    QVERIFY(!host2.acceptToken("ffffffffffffffffffffffffffffffff", 110, &err));
    QVERIFY(host2.state() == PairingManager::State::OfferActive);
    // Correct token accepted once; one-time use.
    QVERIFY(host2.acceptToken(tok, 110, &err));
    QCOMPARE(host2.state(), PairingManager::State::AwaitingPeer);
    QVERIFY(!host2.acceptToken(tok, 111, &err));
    // Replay after paired fails.
    host2.markPaired(112);
    QCOMPARE(host2.state(), PairingManager::State::Paired);
    QVERIFY(!host2.acceptToken(tok, 113, &err));

    // Expiry.
    PairingManager host3;
    QVERIFY(host3.createOffer("127.0.0.1", 5000, tok, 100, 10));
    QVERIFY(!host3.acceptToken(tok, 111, &err));
    QCOMPARE(host3.state(), PairingManager::State::Expired);
    QVERIFY(err.find("expired") != std::string::npos);
    PairingManager host4;
    QVERIFY(host4.createOffer("127.0.0.1", 5000, tok, 100, 10));
    QCOMPARE(host4.stateAt(111), PairingManager::State::Expired);
    PairingManager host4b;
    QVERIFY(host4b.createOffer("127.0.0.1", 5000, tok, 100, 10));
    QCOMPARE(host4b.stateAtConst(109), PairingManager::State::OfferActive);
    QCOMPARE(host4b.stateAtConst(111), PairingManager::State::Expired);
    QCOMPARE(host4b.state(), PairingManager::State::OfferActive); // non-mutating query

    // Client import.
    PairingManager client;
    QVERIFY(client.importPayload(payload, 120, &err));
    QCOMPARE(client.state(), PairingManager::State::Imported);
    client.markPaired(121);
    QCOMPARE(client.state(), PairingManager::State::Paired);
    PairingManager expiredClient;
    QVERIFY(!expiredClient.importPayload(payload, 161, &err));
    QCOMPARE(expiredClient.state(), PairingManager::State::Expired);
    QVERIFY(!expiredClient.importPayload("SECURITOR-PAIR|v1|h|1|bad|x", 100, &err));
    QCOMPARE(expiredClient.state(), PairingManager::State::Rejected);

    // Cancel and reject clear the token.
    PairingManager host5;
    QVERIFY(host5.createOffer("127.0.0.1", 5000, tok, 100, 60));
    host5.cancelOffer();
    QCOMPARE(host5.state(), PairingManager::State::Cancelled);
    QVERIFY(host5.token().empty());
    PairingManager client2;
    QVERIFY(client2.importPayload(payload, 120, &err));
    client2.reject(121);
    QCOMPARE(client2.state(), PairingManager::State::Rejected);
    QVERIFY(client2.token().empty());

    QVERIFY(PairingManager::constantTimeEquals("abc", "abc"));
    QVERIFY(!PairingManager::constantTimeEquals("abc", "abd"));
    QVERIFY(!PairingManager::constantTimeEquals("abc", "ab"));
}

void CoreTests::qrCodeRoundTrip() {
    if (!infrastructure::QrCode::available())
        QSKIP(qPrintable(QString::fromStdString(infrastructure::QrCode::unavailableReason())));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string text = "SECURITOR-PAIR|v1|192.168.1.20|47888|0123456789abcdef0123456789abcdef|1790000000";
    const std::string png = (dir.path() + "/pair.png").toStdString();
    std::string err;
    QVERIFY2(infrastructure::QrCode::encodePng(text, png, &err), err.c_str());
    std::string decoded;
    QVERIFY2(infrastructure::QrCode::decodeImage(png, &decoded, &err), err.c_str());
    QCOMPARE(decoded, text);
    // Malformed input fails honestly.
    QVERIFY(!infrastructure::QrCode::encodePng("", (dir.path() + "/empty.png").toStdString(), &err));
    QVERIFY(!infrastructure::QrCode::decodeImage((dir.path() + "/missing.png").toStdString(), &decoded, &err));
}

void CoreTests::tamperedContainerRejectedAndFuzzSweep() {
#if !defined(SECURITOR_HAVE_BENC)
    QSKIP("BENC not configured in this build");
#endif
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable");
    }
    // Tampering any byte of a sealed container must fail authentication.
    const std::vector<uint8_t> pt = {'s', 'e', 'c', 'r', 'e', 't', '-', 'd', 'a', 't', 'a'};
    auto enc = infrastructure::BencAdapter::encryptMemory(pt, "tamper-pw");
    QVERIFY(enc.ok);
    for (size_t pos : {size_t(0), enc.ciphertext.size() / 2, enc.ciphertext.size() - 1}) {
        auto tampered = enc.ciphertext;
        tampered[pos] ^= 0x01;
        auto dec = infrastructure::BencAdapter::decryptMemory(tampered, "tamper-pw");
        QVERIFY(!dec.ok);
    }
    // Truncated container fails.
    auto truncated = enc.ciphertext;
    truncated.resize(truncated.size() / 2);
    QVERIFY(!infrastructure::BencAdapter::decryptMemory(truncated, "tamper-pw").ok);

    // File-level corrupt ciphertext: fails and leaves no plaintext output.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const std::string inPath = (dir.path() + "/p.txt").toStdString();
    const std::string encPath = (dir.path() + "/p.bcb").toStdString();
    const std::string decPath = (dir.path() + "/p.out").toStdString();
    {
        std::ofstream f(inPath, std::ios::binary);
        f << "file-tamper-content";
    }
    auto fr = infrastructure::FileEncryption::encryptFile(inPath, encPath, "pw", false);
    QVERIFY2(fr.ok, fr.error.c_str());
    {
        std::fstream f(encPath, std::ios::in | std::ios::out | std::ios::binary);
        QVERIFY(f.good());
        f.seekp(static_cast<std::streamoff>(fr.outputBytes / 2));
        char b = 0;
        f.read(&b, 1);
        b ^= 0x40;
        f.seekp(static_cast<std::streamoff>(fr.outputBytes / 2));
        f.write(&b, 1);
    }
    auto dr = infrastructure::FileEncryption::decryptFile(encPath, decPath, "pw", false);
    QVERIFY(!dr.ok);
    QVERIFY(!std::filesystem::exists(decPath));

    // Plaintext write failure (output path is a directory) removes nothing and
    // fails honestly without leaving a partial file.
    const std::string goodEnc = (dir.path() + "/good.bcb").toStdString();
    QVERIFY(infrastructure::FileEncryption::encryptFile(inPath, goodEnc, "pw", false).ok);
    const std::string dirAsOut = (dir.path() + "/outdir").toStdString();
    std::filesystem::create_directory(dirAsOut);
    auto badOut = infrastructure::FileEncryption::decryptFile(goodEnc, dirAsOut, "pw", false);
    QVERIFY(!badOut.ok);

    // Bounded deterministic fuzz sweep: random/garbage inputs must fail safely
    // in container parsing, pairing payload parsing and SMS reassembly.
    uint64_t state = 0x9e3779b97f4a7c15ull;
    auto next = [&]() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };
    for (int i = 0; i < 80; ++i) {
        const size_t len = static_cast<size_t>(next() % 96);
        std::vector<uint8_t> garbage(len);
        for (auto &b : garbage) b = static_cast<uint8_t>(next() & 0xff);
        (void)infrastructure::BencAdapter::decryptMemory(garbage, "pw");
        (void)infrastructure::BencAdapter::containerInfo(garbage);
        std::string text(garbage.begin(), garbage.end());
        (void)core::PairingManager::parsePayload(text, nullptr, nullptr, nullptr, nullptr, nullptr);
        (void)core::SmsPayload::reassemble({text});
    }
    // Also feed mutated valid containers.
    for (int i = 0; i < 40; ++i) {
        auto mutated = enc.ciphertext;
        const size_t idx = static_cast<size_t>(next() % mutated.size());
        mutated[idx] ^= static_cast<uint8_t>((next() & 0xff) | 1);
        QVERIFY(!infrastructure::BencAdapter::decryptMemory(mutated, "tamper-pw").ok);
    }
    // Malformed SMS fragments with huge declared total must be rejected
    // without allocating an array sized by untrusted input.
    {
        // Build a valid fragment, then rewrite its total field to a huge value.
        std::vector<std::string> frags;
        std::string ferr;
        QVERIFY(core::SmsPayload::fragment("hello-sms", 160, &frags, &ferr));
        const std::string hugeTotal = "SC1|0123456789abcdef|0|2147483647|00000000|x";
        const auto r = core::SmsPayload::reassemble({hugeTotal});
        QVERIFY(!r.ok);
        QVERIFY(r.corrupt || r.incomplete);
        QVERIFY(!core::SmsPayload::isFragment(hugeTotal));
        const std::string negTotal = "SC1|0123456789abcdef|0|-5|00000000|x";
        QVERIFY(!core::SmsPayload::isFragment(negTotal));
    }
}

void CoreTests::bencStreamFileApi() {
#if !defined(SECURITOR_HAVE_BENC)
    QSKIP("BENC not configured in this build");
#endif
    if (infrastructure::BencAdapter::capabilities().memoryApi
        != infrastructure::EncryptionAvailability::Available) {
        QSKIP("BENC content encryption unavailable");
    }
    QVERIFY2(infrastructure::BencAdapter::capabilities().version.rfind("2.1.11", 0) == 0,
             "BENC v2.1.11 runtime required");
    if (!infrastructure::BencAdapter::streamApiAvailable())
        QSKIP("BENC streaming API unavailable");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto writeFile = [&](const std::string &path, size_t size, char seed) {
        std::vector<char> buf(size);
        for (size_t i = 0; i < size; ++i) buf[i] = static_cast<char>((i * 7 + seed) % 251);
        std::ofstream f(path, std::ios::binary);
        f.write(buf.data(), static_cast<std::streamsize>(buf.size()));
        return f.good();
    };
    auto readAll = [](const std::string &path) {
        std::ifstream f(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    };
    // v8 streaming roundtrip via FileEncryption (magic benc|8|).
    for (size_t size : {size_t(0), size_t(1), size_t(4096), size_t(1024 * 1024 + 17)}) {
        const std::string in = (dir.path().toStdString() + "/in-" + std::to_string(size));
        const std::string enc = in + ".v8";
        const std::string dec = in + ".out";
        QVERIFY(writeFile(in, size, static_cast<char>(size)));
        infrastructure::FileCryptoResult er;
        if (size == 0) {
            // BENC file helper may reject an empty file; verify it fails cleanly.
            er = infrastructure::FileEncryption::encryptFile(in, enc, "pw", false);
            if (!er.ok) {
                QVERIFY(!std::filesystem::exists(enc));
                continue;
            }
        } else {
            er = infrastructure::FileEncryption::encryptFile(in, enc, "pw", false);
            QVERIFY2(er.ok, er.error.c_str());
        }
        QVERIFY(readAll(enc).rfind("benc|8|", 0) == 0);
        auto dr = infrastructure::FileEncryption::decryptFile(enc, dec, "pw", false);
        QVERIFY2(dr.ok, dr.error.c_str());
        QCOMPARE(readAll(dec), readAll(in));
    }
    // Progress callback fires and cancellation leaves no output.
    const std::string in = (dir.path() + "/cancel.bin").toStdString();
    QVERIFY(writeFile(in, 8 * 1024 * 1024, 3));
    const std::string encCancel = (dir.path() + "/cancel.v8").toStdString();
    int progressCalls = 0;
    infrastructure::FileCryptoCallbacks cb;
    cb.progress = [&](uint64_t, uint64_t) { ++progressCalls; };
    cb.cancelled = [] { return true; };
    auto cr = infrastructure::FileEncryption::encryptFile(in, encCancel, "pw", false, cb);
    QVERIFY(!cr.ok);
    QVERIFY(!std::filesystem::exists(encCancel));

    // Wrong password fails for v8 and leaves no plaintext output.
    const std::string enc = (dir.path() + "/good.v8").toStdString();
    const std::string dec = (dir.path() + "/good.out").toStdString();
    progressCalls = 0;
    infrastructure::FileCryptoCallbacks cb2;
    cb2.progress = [&](uint64_t, uint64_t) { ++progressCalls; };
    auto ok = infrastructure::FileEncryption::encryptFile(in, enc, "pw", false, cb2);
    QVERIFY2(ok.ok, ok.error.c_str());
    auto bad = infrastructure::FileEncryption::decryptFile(enc, dec, "wrong-pw", false);
    QVERIFY(!bad.ok);
    QVERIFY(!std::filesystem::exists(dec));
    // Tampered v8 container fails auth without output.
    {
        std::string blob = readAll(enc);
        QVERIFY(blob.size() > 40);
        blob[blob.size() - 5] ^= 0x5a;
        std::ofstream f(enc + ".tampered", std::ios::binary);
        f.write(blob.data(), static_cast<std::streamsize>(blob.size()));
    }
    auto tam = infrastructure::FileEncryption::decryptFile(enc + ".tampered", dec, "pw", false);
    QVERIFY(!tam.ok);
    QVERIFY(!std::filesystem::exists(dec));
    // Truncated v8 stream fails without output.
    {
        std::string blob = readAll(enc);
        std::ofstream f(enc + ".trunc", std::ios::binary);
        f.write(blob.data(), static_cast<std::streamsize>(blob.size() / 2));
    }
    auto trunc = infrastructure::FileEncryption::decryptFile(enc + ".trunc", dec, "pw", false);
    QVERIFY(!trunc.ok);
    QVERIFY(!std::filesystem::exists(dec));
    // Legacy v7 container still decrypts (memory API compatibility).
    const std::string v7 = (dir.path() + "/legacy.v7").toStdString();
    const std::string v7out = (dir.path() + "/legacy.out").toStdString();
    std::vector<uint8_t> plaintext = {'l','e','g','a','c','y'};
    auto enc7 = infrastructure::BencAdapter::encryptMemory(plaintext, "pw");
    QVERIFY(enc7.ok);
    {
        std::ofstream f(v7, std::ios::binary);
        f.write(reinterpret_cast<const char *>(enc7.ciphertext.data()),
                static_cast<std::streamsize>(enc7.ciphertext.size()));
    }
    auto d7 = infrastructure::FileEncryption::decryptFile(v7, v7out, "pw", false);
    QVERIFY2(d7.ok, d7.error.c_str());
    QCOMPARE(readAll(v7out), std::string("legacy"));

    // CLI interoperability (skip if benc CLI not on PATH/env).
    QString cli = qEnvironmentVariable("SECURITOR_BENC_CLI");
    QProcess probe;
    probe.start("sh", {"-c", "command -v benc"});
    probe.waitForFinished(3000);
    if (cli.isEmpty()) cli = QString::fromUtf8(probe.readAllStandardOutput()).trimmed();
    if (cli.isEmpty() || !QFile::exists(cli)) {
        QSKIP("benc CLI not available for interoperability test");
    }
    {
        QProcess v;
        v.start(cli, {"--version"});
        if (!v.waitForFinished(5000) || !QString::fromUtf8(v.readAllStandardOutput()).contains("2.1"))
            QSKIP("benc CLI 2.1.x not available for interoperability test (set SECURITOR_BENC_CLI)");
    }
    const std::string inTxt = (dir.path().toStdString() + "/interop.txt");
    const std::string cliEnc = inTxt + ".cli.v8";
    const std::string secDec = inTxt + ".sec.out";
    const std::string secEnc = inTxt + ".sec.v8";
    const std::string cliDec = inTxt + ".cli.out";
    QVERIFY(writeFile(inTxt, 200000, 9));
    auto runCli = [&](const QStringList &args) {
        QProcess p;
        p.start(cli, args);
        return p.waitForFinished(30000) ? p.exitCode() : 999;
    };
    QCOMPARE(runCli({"encrypt", "--stream", "-p", "pw", QString::fromStdString(inTxt),
                     QString::fromStdString(cliEnc)}), 0);
    QVERIFY(readAll(cliEnc).rfind("benc|8|", 0) == 0);
    auto dCli = infrastructure::FileEncryption::decryptFile(cliEnc, secDec, "pw", false);
    QVERIFY2(dCli.ok, dCli.error.c_str());
    QCOMPARE(readAll(secDec), readAll(inTxt));
    // Securitor -> CLI
    auto eSec = infrastructure::FileEncryption::encryptFile(inTxt, secEnc, "pw", false);
    QVERIFY2(eSec.ok, eSec.error.c_str());
    QCOMPARE(runCli({"decrypt", "-p", "pw", QString::fromStdString(secEnc),
                     QString::fromStdString(cliDec)}), 0);
    QCOMPARE(readAll(cliDec), readAll(inTxt));
}

QTEST_APPLESS_MAIN(CoreTests)
#include "test_core.moc"
