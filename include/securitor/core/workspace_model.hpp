#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace securitor::core {

enum class NodeType { Folder, File };
enum class SortKey { Name, Modified, Size, Type };

struct WorkspaceNode {
    std::string id;        // opaque physical identifier, never a user-visible name
    std::string parentId;  // empty for root
    std::string name;
    NodeType type = NodeType::File;
    uint64_t size = 0;     // payload size for files; 0 for folders
    int64_t modified = 0;  // caller-supplied timestamp (seconds)
    bool encrypted = false;
};

// Logical workspace hierarchy. Physical identifiers are opaque; metadata
// persistence/encryption must go through an approved encrypted store.
class WorkspaceModel {
public:
    static constexpr size_t kMaxDepth = 64;
    static constexpr size_t kMaxNameLength = 255;

    WorkspaceModel();

    const WorkspaceNode *root() const;
    const WorkspaceNode *node(const std::string &id) const;
    const std::vector<std::string> &childrenIds(const std::string &id) const;

    // Returns new node id, or empty string on validation failure.
    std::string createFolder(const std::string &parentId, const std::string &name,
                             std::string *error = nullptr);
    std::string createFile(const std::string &parentId, const std::string &name,
                           uint64_t size, int64_t modified, bool encrypted,
                           std::string *error = nullptr);
    bool rename(const std::string &id, const std::string &newName, std::string *error = nullptr);
    bool move(const std::string &id, const std::string &newParentId, std::string *error = nullptr);
    std::string copy(const std::string &id, const std::string &newParentId, std::string *error = nullptr);
    bool remove(const std::string &id, std::string *error = nullptr);
    bool setFileSize(const std::string &id, uint64_t size, std::string *error = nullptr);

    std::vector<WorkspaceNode> list(const std::string &folderId, SortKey key = SortKey::Name,
                                    bool ascending = true) const;
    std::vector<WorkspaceNode> search(const std::string &query) const;
    uint64_t totalSize() const;
    size_t depth(const std::string &id) const;

    static bool validName(const std::string &name, std::string *error = nullptr);

    // Persistence hooks (caller stores these in an encrypted vault).
    std::vector<WorkspaceNode> snapshot() const;
    bool restore(const std::vector<WorkspaceNode> &nodes, std::string *error = nullptr);

private:
    static std::string opaqueId();
    bool nameTakenInParent(const std::string &parentId, const std::string &name,
                           const std::string &exceptId, std::string *error) const;
    bool isDescendant(const std::string &candidate, const std::string &ancestor) const;
    bool wouldExceedDepth(const std::string &parentId, const std::string &movingId,
                          std::string *error) const;
    void removeRecursive(const std::string &id);
    std::string copyRecursive(const std::string &id, const std::string &newParentId);

    std::map<std::string, WorkspaceNode> nodes_;
    std::map<std::string, std::vector<std::string>> children_;
    std::string rootId_;
};

} // namespace securitor::core
