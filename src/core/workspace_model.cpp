#include "securitor/core/workspace_model.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <random>

namespace securitor::core {

namespace {

void setErr(std::string *error, const char *msg) {
    if (error) *error = msg;
}

} // namespace

WorkspaceModel::WorkspaceModel() {
    WorkspaceNode root;
    root.id = opaqueId();
    root.type = NodeType::Folder;
    root.name = "";
    rootId_ = root.id;
    nodes_.emplace(root.id, std::move(root));
    children_.emplace(rootId_, std::vector<std::string>{});
}

std::string WorkspaceModel::opaqueId() {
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

bool WorkspaceModel::validName(const std::string &name, std::string *error) {
    if (name.empty() || name.size() > kMaxNameLength) {
        setErr(error, "name must be 1..255 bytes");
        return false;
    }
    if (name == "." || name == "..") {
        setErr(error, "reserved name");
        return false;
    }
    for (unsigned char c : name) {
        if (c == '/' || c == '\\' || c == '\0' || c < 0x20) {
            setErr(error, "name contains forbidden character");
            return false;
        }
    }
    return true;
}

const WorkspaceNode *WorkspaceModel::root() const {
    auto it = nodes_.find(rootId_);
    return it == nodes_.end() ? nullptr : &it->second;
}

const WorkspaceNode *WorkspaceModel::node(const std::string &id) const {
    auto it = nodes_.find(id);
    return it == nodes_.end() ? nullptr : &it->second;
}

const std::vector<std::string> &WorkspaceModel::childrenIds(const std::string &id) const {
    static const std::vector<std::string> empty;
    auto it = children_.find(id);
    return it == children_.end() ? empty : it->second;
}

bool WorkspaceModel::nameTakenInParent(const std::string &parentId, const std::string &name,
                                       const std::string &exceptId, std::string *error) const {
    auto it = children_.find(parentId);
    if (it == children_.end()) return false;
    for (const auto &cid : it->second) {
        if (cid == exceptId) continue;
        auto nit = nodes_.find(cid);
        if (nit != nodes_.end() && nit->second.name == name) {
            setErr(error, "name already exists in folder");
            return true;
        }
    }
    return false;
}

size_t WorkspaceModel::depth(const std::string &id) const {
    size_t d = 0;
    std::string cur = id;
    while (!cur.empty() && cur != rootId_) {
        auto it = nodes_.find(cur);
        if (it == nodes_.end()) return d;
        cur = it->second.parentId;
        if (++d > nodes_.size()) return d; // cycle guard
    }
    return d;
}

bool WorkspaceModel::isDescendant(const std::string &candidate, const std::string &ancestor) const {
    std::string cur = candidate;
    size_t guard = 0;
    while (!cur.empty() && guard++ <= nodes_.size()) {
        if (cur == ancestor) return true;
        auto it = nodes_.find(cur);
        if (it == nodes_.end()) return false;
        cur = it->second.parentId;
    }
    return false;
}

bool WorkspaceModel::wouldExceedDepth(const std::string &parentId, const std::string &movingId,
                                      std::string *error) const {
    size_t base = depth(parentId) + 1;
    if (base > kMaxDepth) {
        setErr(error, "maximum folder depth exceeded");
        return true;
    }
    if (movingId.empty()) return false;
    size_t subtreeDepth = 0;
    std::vector<std::string> stack{movingId};
    while (!stack.empty()) {
        std::string cur = stack.back();
        stack.pop_back();
        size_t d = depth(cur);
        if (d > subtreeDepth) subtreeDepth = d;
        for (const auto &c : childrenIds(cur)) stack.push_back(c);
    }
    size_t movedDepth = subtreeDepth - depth(movingId);
    if (base + movedDepth > kMaxDepth) {
        setErr(error, "maximum folder depth exceeded");
        return true;
    }
    return false;
}

std::string WorkspaceModel::createFolder(const std::string &parentId, const std::string &name,
                                         std::string *error) {
    auto pit = nodes_.find(parentId);
    if (pit == nodes_.end() || pit->second.type != NodeType::Folder) {
        setErr(error, "parent folder not found");
        return {};
    }
    if (!validName(name, error)) return {};
    if (nameTakenInParent(parentId, name, {}, error)) return {};
    if (wouldExceedDepth(parentId, {}, error)) return {};
    WorkspaceNode n;
    n.id = opaqueId();
    n.parentId = parentId;
    n.name = name;
    n.type = NodeType::Folder;
    const std::string id = n.id;
    nodes_.emplace(id, std::move(n));
    children_[parentId].push_back(id);
    children_[id] = {};
    return id;
}

std::string WorkspaceModel::createFile(const std::string &parentId, const std::string &name,
                                       uint64_t size, int64_t modified, bool encrypted,
                                       std::string *error) {
    auto pit = nodes_.find(parentId);
    if (pit == nodes_.end() || pit->second.type != NodeType::Folder) {
        setErr(error, "parent folder not found");
        return {};
    }
    if (!validName(name, error)) return {};
    if (nameTakenInParent(parentId, name, {}, error)) return {};
    if (wouldExceedDepth(parentId, {}, error)) return {};
    WorkspaceNode n;
    n.id = opaqueId();
    n.parentId = parentId;
    n.name = name;
    n.type = NodeType::File;
    n.size = size;
    n.modified = modified;
    n.encrypted = encrypted;
    const std::string id = n.id;
    nodes_.emplace(id, std::move(n));
    children_[parentId].push_back(id);
    return id;
}

bool WorkspaceModel::rename(const std::string &id, const std::string &newName, std::string *error) {
    auto it = nodes_.find(id);
    if (it == nodes_.end() || id == rootId_) {
        setErr(error, "node not found");
        return false;
    }
    if (!validName(newName, error)) return false;
    if (nameTakenInParent(it->second.parentId, newName, id, error)) return false;
    it->second.name = newName;
    return true;
}

bool WorkspaceModel::move(const std::string &id, const std::string &newParentId, std::string *error) {
    auto it = nodes_.find(id);
    if (it == nodes_.end() || id == rootId_) {
        setErr(error, "node not found");
        return false;
    }
    auto pit = nodes_.find(newParentId);
    if (pit == nodes_.end() || pit->second.type != NodeType::Folder) {
        setErr(error, "destination folder not found");
        return false;
    }
    // Cannot move a folder into itself or one of its descendants.
    if (it->second.type == NodeType::Folder && isDescendant(newParentId, id)) {
        setErr(error, "cannot move folder into itself or descendant");
        return false;
    }
    if (it->second.parentId == newParentId) return true;
    if (nameTakenInParent(newParentId, it->second.name, {}, error)) return false;
    if (wouldExceedDepth(newParentId, id, error)) return false;
    auto &oldList = children_[it->second.parentId];
    oldList.erase(std::remove(oldList.begin(), oldList.end(), id), oldList.end());
    it->second.parentId = newParentId;
    children_[newParentId].push_back(id);
    return true;
}

std::string WorkspaceModel::copyRecursive(const std::string &id, const std::string &newParentId) {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) return {};
    WorkspaceNode clone = it->second;
    clone.id = opaqueId();
    clone.parentId = newParentId;
    const std::string newId = clone.id;
    const bool isFolder = clone.type == NodeType::Folder;
    nodes_.emplace(newId, std::move(clone));
    if (isFolder) children_[newId] = {};
    children_[newParentId].push_back(newId);
    if (isFolder) {
        for (const auto &c : childrenIds(id)) {
            copyRecursive(c, newId);
        }
    }
    return newId;
}

std::string WorkspaceModel::copy(const std::string &id, const std::string &newParentId, std::string *error) {
    auto it = nodes_.find(id);
    if (it == nodes_.end() || id == rootId_) {
        setErr(error, "node not found");
        return {};
    }
    auto pit = nodes_.find(newParentId);
    if (pit == nodes_.end() || pit->second.type != NodeType::Folder) {
        setErr(error, "destination folder not found");
        return {};
    }
    if (it->second.type == NodeType::Folder && isDescendant(newParentId, id)) {
        setErr(error, "cannot copy folder into itself or descendant");
        return {};
    }
    if (nameTakenInParent(newParentId, it->second.name, {}, error)) return {};
    if (wouldExceedDepth(newParentId, id, error)) return {};
    return copyRecursive(id, newParentId);
}

void WorkspaceModel::removeRecursive(const std::string &id) {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) return;
    auto childList = children_[id];
    for (const auto &c : childList) removeRecursive(c);
    children_.erase(id);
    nodes_.erase(id);
}

bool WorkspaceModel::remove(const std::string &id, std::string *error) {
    auto it = nodes_.find(id);
    if (it == nodes_.end() || id == rootId_) {
        setErr(error, "node not found");
        return false;
    }
    const std::string parent = it->second.parentId;
    auto &plist = children_[parent];
    plist.erase(std::remove(plist.begin(), plist.end(), id), plist.end());
    removeRecursive(id);
    return true;
}

bool WorkspaceModel::setFileSize(const std::string &id, uint64_t size, std::string *error) {
    auto it = nodes_.find(id);
    if (it == nodes_.end() || it->second.type != NodeType::File) {
        setErr(error, "file not found");
        return false;
    }
    it->second.size = size;
    return true;
}

std::vector<WorkspaceNode> WorkspaceModel::list(const std::string &folderId, SortKey key,
                                                bool ascending) const {
    std::vector<WorkspaceNode> out;
    for (const auto &cid : childrenIds(folderId)) {
        auto it = nodes_.find(cid);
        if (it != nodes_.end()) out.push_back(it->second);
    }
    auto lower = [](const std::string &s) {
        std::string r = s;
        for (char &c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return r;
    };
    std::stable_sort(out.begin(), out.end(), [&](const WorkspaceNode &a, const WorkspaceNode &b) {
        switch (key) {
        case SortKey::Name: return lower(a.name) < lower(b.name);
        case SortKey::Modified: return a.modified < b.modified;
        case SortKey::Size: return a.size < b.size;
        case SortKey::Type:
            if (a.type != b.type) return a.type == NodeType::Folder;
            return lower(a.name) < lower(b.name);
        }
        return false;
    });
    if (!ascending) std::reverse(out.begin(), out.end());
    return out;
}

std::vector<WorkspaceNode> WorkspaceModel::search(const std::string &query) const {
    std::vector<WorkspaceNode> out;
    if (query.empty()) return out;
    std::string q;
    q.reserve(query.size());
    for (char c : query) q += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const auto &kv : nodes_) {
        const auto &n = kv.second;
        if (n.id == rootId_) continue;
        std::string name;
        for (char c : n.name) name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name.find(q) != std::string::npos) out.push_back(n);
    }
    return out;
}

std::vector<WorkspaceNode> WorkspaceModel::snapshot() const {
    std::vector<WorkspaceNode> out;
    out.reserve(nodes_.size());
    // Depth-first pre-order so parents appear before children.
    std::vector<std::string> stack{rootId_};
    while (!stack.empty()) {
        const std::string cur = stack.back();
        stack.pop_back();
        auto it = nodes_.find(cur);
        if (it == nodes_.end()) continue;
        out.push_back(it->second);
        auto cit = children_.find(cur);
        if (cit != children_.end()) {
            for (auto rit = cit->second.rbegin(); rit != cit->second.rend(); ++rit)
                stack.push_back(*rit);
        }
    }
    return out;
}

bool WorkspaceModel::restore(const std::vector<WorkspaceNode> &input, std::string *error) {
    if (input.empty()) {
        setErr(error, "workspace snapshot is empty");
        return false;
    }
    // Exactly one root (empty parentId, folder type).
    std::map<std::string, WorkspaceNode> nodes;
    std::vector<std::string> order;
    std::string rootId;
    for (const auto &n : input) {
        if (n.id.empty()) { setErr(error, "node id missing"); return false; }
        if (nodes.count(n.id)) { setErr(error, "duplicate node id"); return false; }
        if (n.parentId.empty()) {
            if (n.type != NodeType::Folder) { setErr(error, "root must be a folder"); return false; }
            if (!rootId.empty()) { setErr(error, "multiple roots"); return false; }
            rootId = n.id;
        }
        if (!n.name.empty() && n.type != NodeType::Folder && !validName(n.name, error)) return false;
        if (!n.name.empty() && !validName(n.name, error)) return false;
        nodes[n.id] = n;
        order.push_back(n.id);
    }
    if (rootId.empty()) { setErr(error, "root missing"); return false; }
    // Validate parents, build children, check cycles and depth.
    std::map<std::string, std::vector<std::string>> children;
    children[rootId] = {};
    for (const auto &id : order) {
        const auto &n = nodes[id];
        if (id == rootId) continue;
        if (!nodes.count(n.parentId)) { setErr(error, "orphan node: parent missing"); return false; }
        if (n.parentId == id) { setErr(error, "node is its own parent"); return false; }
        children[n.parentId].push_back(id);
    }
    // Cycle/depth check via parent walk.
    for (const auto &id : order) {
        size_t d = 0;
        std::string cur = id;
        while (cur != rootId) {
            auto it = nodes.find(cur);
            if (it == nodes.end()) { setErr(error, "broken hierarchy"); return false; }
            cur = it->second.parentId;
            if (++d > kMaxDepth) { setErr(error, "workspace depth exceeds limit"); return false; }
        }
    }
    nodes_ = std::move(nodes);
    children_ = std::move(children);
    rootId_ = rootId;
    return true;
}

uint64_t WorkspaceModel::totalSize() const {
    uint64_t total = 0;
    for (const auto &kv : nodes_) {
        if (kv.second.type == NodeType::File) total += kv.second.size;
    }
    return total;
}

} // namespace securitor::core
