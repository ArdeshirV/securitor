#include "securitor/core/communication_model.hpp"

#include <algorithm>
#include <cstdio>
#include <random>

namespace securitor::core {

namespace {

void setErr(std::string *error, const char *msg) {
    if (error) *error = msg;
}

} // namespace

std::string CommunicationModel::opaqueId() const {
    static thread_local std::mt19937_64 rng([] {
        std::random_device rd;
        return (static_cast<uint64_t>(rd()) << 32) ^ rd();
    }());
    char buf[33];
    std::snprintf(buf, sizeof buf, "%016llx%016llx",
                  static_cast<unsigned long long>(rng()),
                  static_cast<unsigned long long>(rng()));
    return std::string(buf, 32);
}

std::string CommunicationModel::createIdentity(std::string displayName, std::string fingerprint,
                                               std::string *error) {
    if (displayName.empty()) {
        setErr(error, "display name must not be empty");
        return {};
    }
    if (displayName.size() > 256 || fingerprint.size() > 128) {
        setErr(error, "identity field too long");
        return {};
    }
    Identity id;
    id.id = opaqueId();
    id.displayName = std::move(displayName);
    id.fingerprint = std::move(fingerprint);
    const std::string key = id.id;
    identities_.emplace(key, std::move(id));
    return key;
}

bool CommunicationModel::verifyIdentity(const std::string &id, std::string *error) {
    auto it = identities_.find(id);
    if (it == identities_.end()) {
        setErr(error, "identity not found");
        return false;
    }
    if (it->second.fingerprint.empty()) {
        setErr(error, "identity has no fingerprint to verify");
        return false;
    }
    it->second.verified = true;
    return true;
}

const Identity *CommunicationModel::identity(const std::string &id) const {
    auto it = identities_.find(id);
    return it == identities_.end() ? nullptr : &it->second;
}

std::vector<Identity> CommunicationModel::identities() const {
    std::vector<Identity> out;
    for (const auto &kv : identities_) out.push_back(kv.second);
    return out;
}

std::string CommunicationModel::createContact(std::string displayName, std::string identityId,
                                              std::string address, std::string *error) {
    if (displayName.empty()) {
        setErr(error, "display name must not be empty");
        return {};
    }
    if (displayName.size() > 256 || address.size() > 512) {
        setErr(error, "contact field too long");
        return {};
    }
    if (!identityId.empty() && !identities_.count(identityId)) {
        setErr(error, "identity not found");
        return {};
    }
    Contact c;
    c.id = opaqueId();
    c.displayName = std::move(displayName);
    c.identityId = std::move(identityId);
    c.address = std::move(address);
    const std::string key = c.id;
    contacts_.emplace(key, std::move(c));
    return key;
}

bool CommunicationModel::setContactTrusted(const std::string &id, bool trusted, std::string *error) {
    auto it = contacts_.find(id);
    if (it == contacts_.end()) {
        setErr(error, "contact not found");
        return false;
    }
    it->second.trusted = trusted;
    return true;
}

const Contact *CommunicationModel::contact(const std::string &id) const {
    auto it = contacts_.find(id);
    return it == contacts_.end() ? nullptr : &it->second;
}

std::vector<Contact> CommunicationModel::contacts() const {
    std::vector<Contact> out;
    for (const auto &kv : contacts_) out.push_back(kv.second);
    return out;
}

bool CommunicationModel::restoreIdentity(const Identity &identity, std::string *error) {
    if (identity.id.empty()) {
        setErr(error, "identity id must not be empty");
        return false;
    }
    identities_[identity.id] = identity;
    return true;
}

bool CommunicationModel::restoreContact(const Contact &contact, std::string *error) {
    if (contact.id.empty()) {
        setErr(error, "contact id must not be empty");
        return false;
    }
    contacts_[contact.id] = contact;
    return true;
}

bool CommunicationModel::restoreConversation(const Conversation &conversation,
                                             std::string *error) {
    if (conversation.id.empty()) {
        setErr(error, "conversation id must not be empty");
        return false;
    }
    if (!contacts_.count(conversation.contactId)) {
        setErr(error, "conversation contact not found");
        return false;
    }
    conversations_[conversation.id] = conversation;
    return true;
}

bool CommunicationModel::restoreMessage(const Message &message, std::string *error) {
    if (message.id.empty() || message.conversationId.empty()) {
        setErr(error, "message id and conversation id must not be empty");
        return false;
    }
    auto cit = conversations_.find(message.conversationId);
    if (cit == conversations_.end()) {
        setErr(error, "message conversation not found");
        return false;
    }
    if (messages_.count(message.id)) {
        setErr(error, "duplicate message id");
        return false;
    }
    messages_[message.id] = message;
    cit->second.messageIds.push_back(message.id);
    messageOrder_.push_back(message.id);
    return true;
}

std::string CommunicationModel::openConversation(const std::string &contactId,
                                                 std::string *error) {
    if (!contacts_.count(contactId)) {
        setErr(error, "contact not found");
        return {};
    }
    for (const auto &kv : conversations_) {
        if (kv.second.contactId == contactId) return kv.first;
    }
    Conversation c;
    c.id = opaqueId();
    c.contactId = contactId;
    const std::string key = c.id;
    conversations_.emplace(key, std::move(c));
    return key;
}

std::vector<Conversation> CommunicationModel::conversations() const {
    std::vector<Conversation> out;
    for (const auto &kv : conversations_) out.push_back(kv.second);
    return out;
}

const Conversation *CommunicationModel::conversation(const std::string &id) const {
    auto it = conversations_.find(id);
    return it == conversations_.end() ? nullptr : &it->second;
}

std::string CommunicationModel::appendMessage(const std::string &conversationId,
                                              const std::string &senderId, std::string body,
                                              bool outgoing, int64_t timestamp,
                                              std::string *error) {
    return appendMessageWithId({}, conversationId, senderId, std::move(body), outgoing,
                               timestamp, error);
}

std::string CommunicationModel::appendMessageWithId(const std::string &id,
                                                    const std::string &conversationId,
                                                    const std::string &senderId, std::string body,
                                                    bool outgoing, int64_t timestamp,
                                                    std::string *error) {
    auto cit = conversations_.find(conversationId);
    if (cit == conversations_.end()) {
        setErr(error, "conversation not found");
        return {};
    }
    if (body.empty()) {
        setErr(error, "message body must not be empty");
        return {};
    }
    if (!id.empty() && messages_.count(id)) {
        setErr(error, "duplicate message id");
        return {};
    }
    Message m;
    m.id = id.empty() ? opaqueId() : id;
    m.conversationId = conversationId;
    m.senderId = senderId;
    m.body = std::move(body);
    m.timestamp = timestamp;
    m.outgoing = outgoing;
    m.state = outgoing ? MessageState::Queued : MessageState::Delivered;
    const std::string key = m.id;
    messages_.emplace(key, std::move(m));
    cit->second.messageIds.push_back(key);
    messageOrder_.push_back(key);
    return key;
}

bool CommunicationModel::setMessageRetryCount(const std::string &messageId, int count,
                                             std::string *error) {
    auto it = messages_.find(messageId);
    if (it == messages_.end()) {
        setErr(error, "message not found");
        return false;
    }
    it->second.retryCount = count < 0 ? 0 : count;
    return true;
}

bool CommunicationModel::setMessageState(const std::string &messageId, MessageState state,
                                         std::string *error) {
    auto it = messages_.find(messageId);
    if (it == messages_.end()) {
        setErr(error, "message not found");
        return false;
    }
    it->second.state = state;
    return true;
}

bool CommunicationModel::setAttachment(const std::string &messageId, std::string attachmentId,
                                       std::string *error) {
    auto it = messages_.find(messageId);
    if (it == messages_.end()) {
        setErr(error, "message not found");
        return false;
    }
    it->second.attachmentId = std::move(attachmentId);
    return true;
}

const Message *CommunicationModel::message(const std::string &id) const {
    auto it = messages_.find(id);
    return it == messages_.end() ? nullptr : &it->second;
}

std::vector<Message> CommunicationModel::messagesIn(const std::string &conversationId) const {
    std::vector<Message> out;
    auto cit = conversations_.find(conversationId);
    if (cit == conversations_.end()) return out;
    for (const auto &mid : cit->second.messageIds) {
        auto it = messages_.find(mid);
        if (it != messages_.end()) out.push_back(it->second);
    }
    std::stable_sort(out.begin(), out.end(), [](const Message &a, const Message &b) {
        return a.timestamp < b.timestamp;
    });
    return out;
}

std::vector<std::string> CommunicationModel::pendingOutgoing() const {
    std::vector<std::string> out;
    for (const auto &mid : messageOrder_) {
        auto it = messages_.find(mid);
        if (it == messages_.end()) continue;
        if (it->second.outgoing &&
            (it->second.state == MessageState::Queued || it->second.state == MessageState::Failed)) {
            out.push_back(mid);
        }
    }
    return out;
}

bool CommunicationModel::acknowledge(const std::string &messageId, bool delivered,
                                     std::string *error) {
    auto it = messages_.find(messageId);
    if (it == messages_.end()) {
        setErr(error, "message not found");
        return false;
    }
    if (!it->second.outgoing) {
        setErr(error, "cannot acknowledge an incoming message");
        return false;
    }
    it->second.state = delivered ? MessageState::Delivered : MessageState::Failed;
    return true;
}

bool CommunicationModel::cancel(const std::string &messageId, std::string *error) {
    auto it = messages_.find(messageId);
    if (it == messages_.end()) {
        setErr(error, "message not found");
        return false;
    }
    if (it->second.state == MessageState::Delivered || it->second.state == MessageState::Read) {
        setErr(error, "cannot cancel an already delivered message");
        return false;
    }
    it->second.state = MessageState::Failed;
    return true;
}

} // namespace securitor::core
