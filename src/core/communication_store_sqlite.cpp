#include "securitor/core/communication_store_sqlite.hpp"

namespace securitor::core {

CommunicationStoreSqlite::CommunicationStoreSqlite(std::string dbPath)
    : ownDb_(std::move(dbPath)), db_(&ownDb_) {}

CommunicationStoreSqlite::CommunicationStoreSqlite(Database *shared) : db_(shared) {}

CommunicationStoreSqlite::~CommunicationStoreSqlite() = default;

bool CommunicationStoreSqlite::initialize(std::string *error) {
    if (initialized_) return true;
    if (!db_->isOpen() && !db_->open(error)) return false;
    const char *schema = R"(
        CREATE TABLE IF NOT EXISTS comm_identities (
            id TEXT PRIMARY KEY,
            display_name TEXT NOT NULL,
            fingerprint TEXT NOT NULL,
            verified INTEGER NOT NULL DEFAULT 0
        );
        CREATE TABLE IF NOT EXISTS comm_contacts (
            id TEXT PRIMARY KEY,
            identity_id TEXT NOT NULL,
            display_name TEXT NOT NULL,
            address TEXT NOT NULL,
            trusted INTEGER NOT NULL DEFAULT 0
        );
        CREATE TABLE IF NOT EXISTS comm_conversations (
            id TEXT PRIMARY KEY,
            contact_id TEXT NOT NULL
        );
        CREATE TABLE IF NOT EXISTS comm_messages (
            id TEXT PRIMARY KEY,
            conversation_id TEXT NOT NULL,
            sender_id TEXT NOT NULL,
            body TEXT NOT NULL,
            timestamp INTEGER NOT NULL DEFAULT 0,
            state INTEGER NOT NULL DEFAULT 0,
            attachment_id TEXT NOT NULL DEFAULT '',
            outgoing INTEGER NOT NULL DEFAULT 0,
            retry_count INTEGER NOT NULL DEFAULT 0
        );
    )";
    if (!db_->exec(schema, error)) return false;
    // Schema migration for vaults created before retry_count existed.
    {
        std::string migErr;
        auto info = db_->prepare("PRAGMA table_info(comm_messages);", nullptr);
        bool hasRetry = false;
        if (info.step(nullptr)) {
            do {
                if (info.getText(1) == "retry_count") { hasRetry = true; break; }
            } while (info.step(nullptr));
        }
        if (!hasRetry) {
            if (!db_->exec("ALTER TABLE comm_messages ADD COLUMN retry_count INTEGER NOT NULL DEFAULT 0;",
                           &migErr)) {
                if (error) *error = "comm_messages migration failed: " + migErr;
                return false;
            }
        }
    }
    initialized_ = true;
    return true;
}

bool CommunicationStoreSqlite::load(CommunicationModel *model, std::string *error) const {
    if (!model) {
        if (error) *error = "null output";
        return false;
    }
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    {
        auto stmt = db_->prepare(
            "SELECT id, display_name, fingerprint, verified FROM comm_identities;", error);
        bool first = stmt.step(error);
        if (!first && stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false;
        }
        if (first) {
            do {
                Identity id;
                id.id = stmt.getText(0);
                id.displayName = stmt.getText(1);
                id.fingerprint = stmt.getText(2);
                id.verified = stmt.getBool(3);
                if (!id.id.empty()) model->restoreIdentity(id);
            } while (stmt.step(error));
            if (stmt.hasError()) {
                if (error && error->empty()) *error = stmt.lastError();
                return false;
            }
        }
    }
    {
        auto stmt = db_->prepare(
            "SELECT id, identity_id, display_name, address, trusted FROM comm_contacts;", error);
        bool first = stmt.step(error);
        if (!first && stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false;
        }
        if (first) {
            do {
                Contact c;
                c.id = stmt.getText(0);
                c.identityId = stmt.getText(1);
                c.displayName = stmt.getText(2);
                c.address = stmt.getText(3);
                c.trusted = stmt.getBool(4);
                if (!c.id.empty()) model->restoreContact(c);
            } while (stmt.step(error));
            if (stmt.hasError()) {
                if (error && error->empty()) *error = stmt.lastError();
                return false;
            }
        }
    }
    {
        auto stmt = db_->prepare("SELECT id, contact_id FROM comm_conversations;", error);
        bool first = stmt.step(error);
        if (!first && stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false;
        }
        if (first) {
            do {
                Conversation c;
                c.id = stmt.getText(0);
                c.contactId = stmt.getText(1);
                if (!c.id.empty()) model->restoreConversation(c);
            } while (stmt.step(error));
            if (stmt.hasError()) {
                if (error && error->empty()) *error = stmt.lastError();
                return false;
            }
        }
    }
    {
        auto stmt = db_->prepare(
            "SELECT id, conversation_id, sender_id, body, timestamp, state, attachment_id, outgoing, "
            "retry_count FROM comm_messages ORDER BY timestamp, rowid;", error);
        bool first = stmt.step(error);
        if (!first && stmt.hasError()) {
            if (error && error->empty()) *error = stmt.lastError();
            return false;
        }
        if (first) {
            do {
                Message m;
                m.id = stmt.getText(0);
                m.conversationId = stmt.getText(1);
                m.senderId = stmt.getText(2);
                m.body = stmt.getText(3);
                m.timestamp = stmt.getInt64(4);
                m.state = static_cast<MessageState>(stmt.getInt64(5));
                m.attachmentId = stmt.getText(6);
                m.outgoing = stmt.getBool(7);
                m.retryCount = static_cast<int>(stmt.getInt64(8));
                if (!m.id.empty()) model->restoreMessage(m);
            } while (stmt.step(error));
            if (stmt.hasError()) {
                if (error && error->empty()) *error = stmt.lastError();
                return false;
            }
        }
    }
    return true;
}

bool CommunicationStoreSqlite::save(const CommunicationModel &model, std::string *error) const {
    if (!initialized_ || !db_) {
        if (error) *error = "store not initialized";
        return false;
    }
    if (!db_->beginTransaction(error)) return false;
    bool ok = db_->exec("DELETE FROM comm_messages; DELETE FROM comm_conversations; "
                       "DELETE FROM comm_contacts; DELETE FROM comm_identities;", error);
    auto insertIdentity = [&](const Identity &id) {
        if (!ok) return;
        auto stmt = db_->prepare(
            "INSERT INTO comm_identities(id, display_name, fingerprint, verified) "
            "VALUES(?, ?, ?, ?);", error);
        if (!stmt.bind(1, id.id) || !stmt.bind(2, id.displayName) ||
            !stmt.bind(3, id.fingerprint) || !stmt.bind(4, id.verified ? 1 : 0)) {
            ok = false;
            return;
        }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    };
    for (const auto &id : model.identities()) insertIdentity(id);
    for (const auto &c : model.contacts()) {
        if (!ok) break;
        auto stmt = db_->prepare(
            "INSERT INTO comm_contacts(id, identity_id, display_name, address, trusted) "
            "VALUES(?, ?, ?, ?, ?);", error);
        if (!stmt.bind(1, c.id) || !stmt.bind(2, c.identityId) ||
            !stmt.bind(3, c.displayName) || !stmt.bind(4, c.address) ||
            !stmt.bind(5, c.trusted ? 1 : 0)) {
            ok = false;
            break;
        }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    }
    for (const auto &conv : model.conversations()) {
        if (!ok) break;
        auto stmt = db_->prepare(
            "INSERT INTO comm_conversations(id, contact_id) VALUES(?, ?);", error);
        if (!stmt.bind(1, conv.id) || !stmt.bind(2, conv.contactId)) {
            ok = false;
            break;
        }
        stmt.step(error);
        if (!stmt.lastStepSuccess()) ok = false;
    }
    // Persist messages per conversation (bodies stored inside the encrypted vault).
    for (const auto &conv : model.conversations()) {
        for (const auto &m : model.messagesIn(conv.id)) {
            if (!ok) break;
            auto stmt = db_->prepare(
                "INSERT INTO comm_messages(id, conversation_id, sender_id, body, timestamp, state, "
                "attachment_id, outgoing, retry_count) VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?);", error);
            if (!stmt.bind(1, m.id) || !stmt.bind(2, m.conversationId) ||
                !stmt.bind(3, m.senderId) || !stmt.bind(4, m.body) ||
                !stmt.bind(5, m.timestamp) ||
                !stmt.bind(6, static_cast<int64_t>(m.state)) ||
                !stmt.bind(7, m.attachmentId) ||
                !stmt.bind(8, m.outgoing ? 1 : 0) ||
                !stmt.bind(9, static_cast<int64_t>(m.retryCount))) {
                ok = false;
                break;
            }
            stmt.step(error);
            if (!stmt.lastStepSuccess()) ok = false;
        }
    }
    if (ok) {
        if (!db_->commit(error)) ok = false;
    } else {
        db_->rollback(nullptr);
    }
    return ok;
}

} // namespace securitor::core
