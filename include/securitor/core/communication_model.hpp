#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace securitor::core {

enum class MessageState { Draft, Queued, Sending, Sent, Delivered, Read, Failed };

struct Identity {
    std::string id;           // opaque local id
    std::string displayName;
    std::string fingerprint;  // e.g. "bd4f...1122" (verification material)
    bool verified = false;
};

struct Contact {
    std::string id;           // opaque local id
    std::string identityId;   // may reference a known Identity
    std::string displayName;
    std::string address;      // optional peer address/endpoint
    bool trusted = false;
};

struct Message {
    std::string id;
    std::string conversationId;
    std::string senderId;
    std::string body;         // plaintext envelope body (never persisted in clear)
    int64_t timestamp = 0;
    MessageState state = MessageState::Draft;
    std::string attachmentId;
    bool outgoing = true;
    int retryCount = 0;
};

struct Conversation {
    std::string id;
    std::string contactId;
    std::vector<std::string> messageIds;
};

// Qt-free communication domain model: identities, contacts, conversations,
// messages and an offline queue. Persistence and transport are intentionally
// not implemented here (transport depends on libsecnet; persistence must be
// encrypted through BENC).
class CommunicationModel {
public:
    std::string createIdentity(std::string displayName, std::string fingerprint,
                               std::string *error = nullptr);
    bool verifyIdentity(const std::string &id, std::string *error = nullptr);
    const Identity *identity(const std::string &id) const;
    std::vector<Identity> identities() const;

    std::string createContact(std::string displayName, std::string identityId,
                              std::string address, std::string *error = nullptr);
    bool setContactTrusted(const std::string &id, bool trusted, std::string *error = nullptr);
    const Contact *contact(const std::string &id) const;
    std::vector<Contact> contacts() const;

    std::string openConversation(const std::string &contactId, std::string *error = nullptr);
    std::vector<Conversation> conversations() const;
    const Conversation *conversation(const std::string &id) const;

    std::string appendMessage(const std::string &conversationId, const std::string &senderId,
                              std::string body, bool outgoing, int64_t timestamp,
                              std::string *error = nullptr);
    // Append with a caller-provided stable id (e.g. peer message id for
    // deduplication). Returns empty and sets error if the id already exists.
    std::string appendMessageWithId(const std::string &id, const std::string &conversationId,
                                    const std::string &senderId, std::string body,
                                    bool outgoing, int64_t timestamp,
                                    std::string *error = nullptr);
    bool setMessageState(const std::string &messageId, MessageState state,
                         std::string *error = nullptr);
    bool setMessageRetryCount(const std::string &messageId, int count,
                              std::string *error = nullptr);
    bool setAttachment(const std::string &messageId, std::string attachmentId,
                       std::string *error = nullptr);
    const Message *message(const std::string &id) const;
    std::vector<Message> messagesIn(const std::string &conversationId) const;

    // Restore persisted metadata with stable ids (used by stores on load).
    bool restoreIdentity(const Identity &identity, std::string *error = nullptr);
    bool restoreContact(const Contact &contact, std::string *error = nullptr);
    bool restoreConversation(const Conversation &conversation, std::string *error = nullptr);
    bool restoreMessage(const Message &message, std::string *error = nullptr);

    // Offline queue: outgoing queued messages awaiting transport.
    std::vector<std::string> pendingOutgoing() const;
    bool acknowledge(const std::string &messageId, bool delivered, std::string *error = nullptr);
    bool cancel(const std::string &messageId, std::string *error = nullptr);

private:
    std::string opaqueId() const;
    std::map<std::string, Identity> identities_;
    std::map<std::string, Contact> contacts_;
    std::map<std::string, Conversation> conversations_;
    std::map<std::string, Message> messages_;
    std::vector<std::string> messageOrder_;
};

} // namespace securitor::core
