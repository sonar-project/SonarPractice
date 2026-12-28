#include "ImportOrganizerSession.h"

#include "FileImportUtils.h"
#include "fnv1a.h"

#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <utility>

namespace {

    QStringList splitRelativePath(const QString &relativePath) {
        const QString normalized = QDir::fromNativeSeparators(relativePath).trimmed();
        if (normalized.isEmpty() || normalized == QLatin1String(".")) {
            return {};
        }
        return normalized.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    }

    QString joinRelative(const QString &dir, const QString &name) {
        if (dir.isEmpty() || dir == QLatin1String(".")) {
            return name;
        }
        if (name.isEmpty()) {
            return dir;
        }
        return dir + QLatin1Char('/') + name;
    }

    /// Name of a node without copying it; QHash::value() would copy the whole node.
    template <typename Node> QStringView nodeName(const QHash<qint64, Node> &nodes, qint64 id) {
        const auto it = nodes.constFind(id);
        return it == nodes.cend() ? QStringView() : QStringView(it->name);
    }

} // namespace

void ImportOrganizerSession::reset() {
    m_sourceNodes.clear();
    m_targetNodes.clear();
    m_sourceChildren.clear();
    m_targetChildren.clear();
    m_filterMode = OrganizerFilterMode::All;
    m_searchText.clear();
    m_nextId = 1;

    Node root;
    root.id = kRootNodeId;
    root.parentId = kInvalidNodeId;
    root.name = m_managedRootName;
    root.isFolder = true;
    root.expanded = true;
    m_targetNodes.insert(kRootNodeId, root);
}

void ImportOrganizerSession::setExistingHashes(QSet<QString> hashes) {
    m_existingHashes = std::move(hashes);
}

void ImportOrganizerSession::setManagedRootName(const QString &name) {
    const QString trimmed = name.trimmed();
    m_managedRootName = trimmed.isEmpty() ? QStringLiteral("Library") : trimmed;
    if (auto *root = nodeById(kRootNodeId)) {
        root->name = m_managedRootName;
    }
}

void ImportOrganizerSession::preloadTargetFolders(const QStringList &relativeFolderPaths) {
    for (const QString &relativePath : relativeFolderPaths) {
        const QStringList segments = splitRelativePath(relativePath);
        if (segments.isEmpty()) {
            continue;
        }
        const qint64 folderId = ensureFolderPath(false, kRootNodeId, segments);
        if (Node *folder = nodeById(folderId)) {
            folder->isExistingManaged = true;
        }
    }
}

bool ImportOrganizerSession::buildSourceFromScan(const QStringList &paths,
                                                const QStringList &allowedExtensions,
                                                const std::atomic_bool *cancelRequested) {
    m_sourceNodes.clear();
    m_sourceChildren.clear();

    PathParams pathParams;
    pathParams.paths = paths;
    pathParams.extensions = allowedExtensions;
    PathParameters params(pathParams);

    const QList<CollectedFile> collected =
        FileImportUtils::collectEntriesFromPaths(params, cancelRequested);
    if (cancelRequested != nullptr && cancelRequested->load(std::memory_order_acquire)) {
        return false;
    }

    struct ScannedFile {
        CollectedFile collected;
        QString hash;
        OrganizerEntryStatus status{OrganizerEntryStatus::Ready};
    };

    QList<ScannedFile> scanned;
    scanned.reserve(collected.size());
    QHash<QString, int> hashCounts;

    for (const CollectedFile &file : collected) {
        if (cancelRequested != nullptr && cancelRequested->load(std::memory_order_acquire)) {
            return false;
        }

        ScannedFile entry;
        entry.collected = file;
        const QFileInfo info(file.absolutePath);
        if (!info.exists() || !info.isFile() || info.size() <= 0) {
            entry.hash = QStringLiteral("0");
            entry.status = OrganizerEntryStatus::Defect;
        } else {
            entry.hash = FNV1a::calculate(file.absolutePath);
            if (entry.hash.isEmpty()) {
                entry.status = OrganizerEntryStatus::Defect;
            } else if (m_existingHashes.contains(entry.hash)) {
                entry.status = OrganizerEntryStatus::AlreadyInDatabase;
            } else {
                entry.status = OrganizerEntryStatus::Ready;
                hashCounts[entry.hash] += 1;
            }
        }
        scanned.append(std::move(entry));
    }

    QHash<QString, bool> firstDuplicateKept;
    for (ScannedFile &entry : scanned) {
        if (entry.status != OrganizerEntryStatus::Ready) {
            continue;
        }
        if (hashCounts.value(entry.hash) > 1) {
            entry.status = OrganizerEntryStatus::DuplicateInBatch;
        }
    }

    for (const ScannedFile &entry : scanned) {
        const QFileInfo info(entry.collected.absolutePath);
        QStringList folderSegments = splitRelativePath(entry.collected.sourceRelativePath);
        QString fileName = info.fileName();
        if (!folderSegments.isEmpty()) {
            fileName = folderSegments.takeLast();
        }

        const qint64 parentId = ensureFolderPath(true, kRootNodeId, folderSegments);

        Node fileNode;
        fileNode.id = nextId();
        fileNode.parentId = parentId == kInvalidNodeId ? kRootNodeId : parentId;
        // For source, root children use parentId kRootNodeId but root isn't in sourceNodes.
        if (folderSegments.isEmpty()) {
            fileNode.parentId = kRootNodeId;
        }
        fileNode.name = fileName;
        fileNode.isFolder = false;
        fileNode.status = entry.status;
        fileNode.absolutePath = entry.collected.absolutePath;
        fileNode.importRoot = entry.collected.importRoot;
        fileNode.sourceDisplayPath = entry.collected.sourceRelativePath;
        fileNode.fileHash = entry.hash;

        if (entry.status == OrganizerEntryStatus::Ready) {
            fileNode.checked = true;
        } else if (entry.status == OrganizerEntryStatus::DuplicateInBatch) {
            if (!firstDuplicateKept.value(entry.hash, false)) {
                fileNode.checked = true;
                firstDuplicateKept.insert(entry.hash, true);
            } else {
                fileNode.checked = false;
            }
        } else {
            fileNode.checked = false;
        }

        insertNode(true, std::move(fileNode));
    }

    return !scanned.isEmpty();
}

qint64 ImportOrganizerSession::addTargetFolder(qint64 parentFolderId, const QString &folderName) {
    const QString trimmed = folderName.trimmed();
    if (trimmed.isEmpty()) {
        return kInvalidNodeId;
    }

    qint64 parentId = parentFolderId;
    if (parentId == kInvalidNodeId) {
        parentId = kRootNodeId;
    }
    const Node *parent = nodeById(parentId);
    if (parent == nullptr || !parent->isFolder) {
        return kInvalidNodeId;
    }

    if (const qint64 existing = findChildFolder(false, parentId, trimmed);
        existing != kInvalidNodeId) {
        return existing;
    }

    Node folder;
    folder.id = nextId();
    folder.parentId = parentId;
    folder.name = trimmed;
    folder.isFolder = true;
    folder.expanded = true;
    return insertNode(false, std::move(folder));
}

qint64 ImportOrganizerSession::resolveTargetFolderId(qint64 nodeId) const {
    if (nodeId == kInvalidNodeId) {
        return kRootNodeId;
    }
    const Node *node = nodeById(nodeId);
    if (node == nullptr) {
        return kRootNodeId;
    }
    if (node->isFolder) {
        return nodeId;
    }
    return node->parentId == kInvalidNodeId ? kRootNodeId : node->parentId;
}

bool ImportOrganizerSession::mapNodes(const QList<qint64> &sourceNodeIds, qint64 targetFolderId,
                                      bool includeFolderWrapper) {
    const qint64 targetId = resolveTargetFolderId(targetFolderId);
    const Node *targetFolder = nodeById(targetId);
    if (targetFolder == nullptr || !targetFolder->isFolder) {
        return false;
    }

    bool mappedAny = false;
    QList<qint64> mappedSourceIds;
    for (const qint64 sourceId : sourceNodeIds) {
        const auto sourceIt = m_sourceNodes.constFind(sourceId);
        if (sourceIt == m_sourceNodes.cend()) {
            continue;
        }

        const Node &source = *sourceIt;
        if (source.isFolder) {
            if (deepCopyToTarget(sourceId, targetId, includeFolderWrapper, &mappedSourceIds) !=
                kInvalidNodeId) {
                mappedAny = true;
            }
        } else if (source.checked && source.status != OrganizerEntryStatus::AlreadyInDatabase &&
                   source.status != OrganizerEntryStatus::Defect) {
            if (deepCopyToTarget(sourceId, targetId, true, &mappedSourceIds) != kInvalidNodeId) {
                mappedAny = true;
            }
        }
    }

    for (const qint64 mappedId : std::as_const(mappedSourceIds)) {
        if (m_sourceNodes.contains(mappedId)) {
            removeNodeRecursive(true, mappedId);
        }
    }

    if (mappedAny) {
        cleanupEmptyFolders(true, kRootNodeId);
    }
    return mappedAny;
}

bool ImportOrganizerSession::unmapNodes(const QList<qint64> &targetNodeIds) {
    bool unmappedAny = false;
    QList<qint64> ordered = targetNodeIds;
    // Unmap deeper nodes first by processing files then folders.
    std::ranges::sort(ordered, [this](qint64 a, qint64 b) {
        const auto itA = m_targetNodes.constFind(a);
        const auto itB = m_targetNodes.constFind(b);
        // Unknown ids are skipped below; they only need a consistent place in the order.
        const bool folderA = itA != m_targetNodes.cend() && itA->isFolder;
        const bool folderB = itB != m_targetNodes.cend() && itB->isFolder;
        return folderA != folderB ? folderB : a > b;
    });

    for (const qint64 nodeId : std::as_const(ordered)) {
        if (unmapNode(nodeId)) {
            unmappedAny = true;
        }
    }

    // One pass at the end is enough: it covers the whole tree.
    if (unmappedAny) {
        cleanupEmptyFolders(false, kRootNodeId);
    }
    return unmappedAny;
}

bool ImportOrganizerSession::unmapNode(qint64 nodeId) {
    const auto nodeIt = m_targetNodes.constFind(nodeId);
    if (nodeIt == m_targetNodes.cend() || nodeId == kRootNodeId) {
        return false;
    }

    if (!nodeIt->isFolder) {
        // Only adds to m_sourceNodes, the target node stays in place.
        restoreSourcePath(*nodeIt);
        removeNodeRecursive(false, nodeId);
        return true;
    }

    // Unmapping children changes m_targetNodes, so nodeIt is not valid after that.
    const bool isExistingManaged = nodeIt->isExistingManaged;
    bool unmappedAny = false;
    const QList<qint64> children = childIds(false, nodeId);
    for (const qint64 childId : children) {
        if (unmapNode(childId)) {
            unmappedAny = true;
        }
    }
    // Keep preloaded folders; remove folders created in this session once they are empty.
    if (!isExistingManaged && !hasChildren(false, nodeId)) {
        removeNodeRecursive(false, nodeId);
        unmappedAny = true;
    }
    return unmappedAny;
}

bool ImportOrganizerSession::setSourceChecked(qint64 nodeId, bool checked) {
    Node *node = m_sourceNodes.contains(nodeId) ? &m_sourceNodes[nodeId] : nullptr;
    if (node == nullptr || node->isFolder) {
        return false;
    }
    if (node->status == OrganizerEntryStatus::AlreadyInDatabase ||
        node->status == OrganizerEntryStatus::Defect) {
        return false;
    }

    if (checked && node->status == OrganizerEntryStatus::DuplicateInBatch &&
        !node->fileHash.isEmpty()) {
        for (auto it = m_sourceNodes.begin(); it != m_sourceNodes.end(); ++it) {
            if (it->isFolder || it.key() == nodeId) {
                continue;
            }
            if (it->fileHash == node->fileHash) {
                it->checked = false;
            }
        }
    }

    node->checked = checked;
    return true;
}

bool ImportOrganizerSession::setExpanded(bool sourceSide, qint64 nodeId, bool expanded) {
    if (!sourceSide && nodeId == kRootNodeId) {
        if (Node *root = nodeById(kRootNodeId)) {
            root->expanded = expanded;
            return true;
        }
        return false;
    }

    QHash<qint64, Node> &nodes = sourceSide ? m_sourceNodes : m_targetNodes;
    auto it = nodes.find(nodeId);
    if (it == nodes.end() || !it->isFolder) {
        return false;
    }
    it->expanded = expanded;
    return true;
}

void ImportOrganizerSession::expandAll(bool sourceSide, bool expanded) {
    QHash<qint64, Node> &nodes = sourceSide ? m_sourceNodes : m_targetNodes;
    for (auto it = nodes.begin(); it != nodes.end(); ++it) {
        if (it->isFolder) {
            it->expanded = expanded;
        }
    }
    if (!sourceSide) {
        if (Node *root = nodeById(kRootNodeId)) {
            root->expanded = expanded;
        }
    }
}

void ImportOrganizerSession::setFilterMode(OrganizerFilterMode mode) { m_filterMode = mode; }

void ImportOrganizerSession::setSearchText(const QString &text) { m_searchText = text.trimmed(); }

OrganizerFilterMode ImportOrganizerSession::filterMode() const { return m_filterMode; }

QString ImportOrganizerSession::searchText() const { return m_searchText; }

QList<ImportOrganizerSession::FlatRow>
ImportOrganizerSession::sourceFlatRows() const {
    QList<FlatRow> rows;
    buildFlat(true, kRootNodeId, 0, rows);
    return rows;
}

QList<ImportOrganizerSession::FlatRow>
ImportOrganizerSession::targetFlatRows() const {
    QList<FlatRow> rows;
    // Always show root.
    const Node *root = nodeById(kRootNodeId);
    if (root == nullptr) {
        return rows;
    }
    FlatRow rootRow;
    rootRow.nodeId = kRootNodeId;
    rootRow.parentId = kInvalidNodeId;
    rootRow.depth = 0;
    rootRow.name = root->name;
    rootRow.isFolder = true;
    rootRow.expanded = root->expanded;
    rootRow.hasChildren = hasChildren(false, kRootNodeId);
    rows.append(rootRow);
    if (root->expanded) {
        buildFlat(false, kRootNodeId, 1, rows);
    }
    return rows;
}

QList<OrganizerPlannedEntry> ImportOrganizerSession::collectPlannedEntries() const {
    QList<OrganizerPlannedEntry> entries;
    collectPlannedRecursive(kRootNodeId, QString(), entries);
    return entries;
}

int ImportOrganizerSession::plannedFileCount() const {
    int count = 0;
    for (const Node &node : m_targetNodes) {
        if (!node.isFolder) {
            ++count;
        }
    }
    return count;
}

int ImportOrganizerSession::sourceFileCount() const {
    int count = 0;
    for (const Node &node : m_sourceNodes) {
        if (!node.isFolder) {
            ++count;
        }
    }
    return count;
}

QString ImportOrganizerSession::managedRootName() const { return m_managedRootName; }

qint64 ImportOrganizerSession::nextId() { return m_nextId++; }

ImportOrganizerSession::Node *ImportOrganizerSession::nodeById(qint64 id) {
    if (id == kRootNodeId) {
        auto it = m_targetNodes.find(kRootNodeId);
        return it == m_targetNodes.end() ? nullptr : &(*it);
    }
    if (m_sourceNodes.contains(id)) {
        return &m_sourceNodes[id];
    }
    if (m_targetNodes.contains(id)) {
        return &m_targetNodes[id];
    }
    return nullptr;
}

const ImportOrganizerSession::Node *ImportOrganizerSession::nodeById(qint64 id) const {
    if (id == kRootNodeId) {
        auto it = m_targetNodes.constFind(kRootNodeId);
        return it == m_targetNodes.cend() ? nullptr : &(*it);
    }
    auto sourceIt = m_sourceNodes.constFind(id);
    if (sourceIt != m_sourceNodes.cend()) {
        return &(*sourceIt);
    }
    auto targetIt = m_targetNodes.constFind(id);
    if (targetIt != m_targetNodes.cend()) {
        return &(*targetIt);
    }
    return nullptr;
}

qint64 ImportOrganizerSession::insertNode(bool sourceSide, Node &&node) {
    const qint64 id = node.id;
    (sourceSide ? m_sourceChildren : m_targetChildren)[node.parentId].append(id);
    (sourceSide ? m_sourceNodes : m_targetNodes).emplace(id, std::move(node));
    return id;
}

QList<qint64> ImportOrganizerSession::unsortedChildIds(bool sourceSide, qint64 parentId) const {
    return (sourceSide ? m_sourceChildren : m_targetChildren).value(parentId);
}

bool ImportOrganizerSession::hasChildren(bool sourceSide, qint64 parentId) const {
    return (sourceSide ? m_sourceChildren : m_targetChildren).contains(parentId);
}

QList<qint64> ImportOrganizerSession::childIds(bool sourceSide, qint64 parentId) const {
    QList<qint64> children = unsortedChildIds(sourceSide, parentId);
    if (sourceSide && parentId == kRootNodeId) {
        // The top level of the source keeps the scan order.
        return children;
    }
    const QHash<qint64, Node> &nodes = sourceSide ? m_sourceNodes : m_targetNodes;
    std::ranges::stable_sort(children, [&nodes](qint64 a, qint64 b) {
        return QString::localeAwareCompare(nodeName(nodes, a), nodeName(nodes, b)) < 0;
    });
    return children;
}

qint64 ImportOrganizerSession::ensureFolderPath(bool sourceSide, qint64 parentId,
                                                const QStringList &segments) {
    qint64 current = parentId;
    for (const QString &segment : segments) {
        qint64 existing = findChildFolder(sourceSide, current, segment);
        if (existing != kInvalidNodeId) {
            current = existing;
            continue;
        }

        Node folder;
        folder.id = nextId();
        folder.parentId = current;
        folder.name = segment;
        folder.isFolder = true;
        folder.expanded = true;

        current = insertNode(sourceSide, std::move(folder));
    }
    return current;
}

qint64 ImportOrganizerSession::findChildFolder(bool sourceSide, qint64 parentId,
                                               const QString &name) const {
    const QList<qint64> children = unsortedChildIds(sourceSide, parentId);
    const QHash<qint64, Node> &nodes = sourceSide ? m_sourceNodes : m_targetNodes;
    for (const qint64 childId : children) {
        const auto child = nodes.constFind(childId);
        if (child != nodes.cend() && child->isFolder && child->name == name) {
            return childId;
        }
    }
    return kInvalidNodeId;
}

void ImportOrganizerSession::removeNodeRecursive(bool sourceSide, qint64 nodeId) {
    if (!sourceSide && nodeId == kRootNodeId) {
        return;
    }

    // Take the list out first, so that children do not have to remove themselves from it.
    const QList<qint64> children = (sourceSide ? m_sourceChildren : m_targetChildren).take(nodeId);
    for (const qint64 childId : children) {
        removeNodeRecursive(sourceSide, childId);
    }

    QHash<qint64, Node> &nodes = sourceSide ? m_sourceNodes : m_targetNodes;
    const auto it = nodes.constFind(nodeId);
    if (it == nodes.cend()) {
        return;
    }
    const qint64 parentId = it->parentId;
    nodes.erase(it);

    QHash<qint64, QList<qint64>> &childLists = sourceSide ? m_sourceChildren : m_targetChildren;
    const auto siblings = childLists.find(parentId);
    if (siblings != childLists.end()) {
        siblings->removeOne(nodeId);
        // hasChildren() relies on empty lists not being kept.
        if (siblings->isEmpty()) {
            childLists.erase(siblings);
        }
    }
}

void ImportOrganizerSession::cleanupEmptyFolders(bool sourceSide, qint64 parentId) {
    const QList<qint64> children = unsortedChildIds(sourceSide, parentId);
    for (const qint64 childId : children) {
        const Node *child = nullptr;
        if (sourceSide) {
            const auto it = m_sourceNodes.constFind(childId);
            child = it == m_sourceNodes.cend() ? nullptr : &(*it);
        } else {
            child = nodeById(childId);
        }
        if (child == nullptr || !child->isFolder) {
            continue;
        }
        if (!sourceSide && child->isExistingManaged) {
            cleanupEmptyFolders(sourceSide, childId);
            continue;
        }
        cleanupEmptyFolders(sourceSide, childId);
        if (!hasChildren(sourceSide, childId)) {
            removeNodeRecursive(sourceSide, childId);
        }
    }
}

qint64 ImportOrganizerSession::deepCopyToTarget(qint64 sourceNodeId, qint64 targetParentId,
                                                bool includeFolderWrapper,
                                                QList<qint64> *mappedSourceIds) {
    const auto sourceIt = m_sourceNodes.constFind(sourceNodeId);
    if (sourceIt == m_sourceNodes.cend()) {
        return kInvalidNodeId;
    }
    // Copying only adds to m_targetNodes, so references into m_sourceNodes stay valid.
    const Node &source = *sourceIt;

    if (source.isFolder) {
        qint64 folderTargetId = targetParentId;
        if (includeFolderWrapper) {
            folderTargetId = findChildFolder(false, targetParentId, source.name);
            if (folderTargetId == kInvalidNodeId) {
                Node folder;
                folder.id = nextId();
                folder.parentId = targetParentId;
                folder.name = source.name;
                folder.isFolder = true;
                folder.expanded = true;
                folderTargetId = insertNode(false, std::move(folder));
            }
        }

        bool copiedAny = false;
        const QList<qint64> children = childIds(true, sourceNodeId);
        for (const qint64 childId : children) {
            const auto childIt = m_sourceNodes.constFind(childId);
            if (childIt == m_sourceNodes.cend()) {
                continue;
            }
            const Node &child = *childIt;
            if (child.isFolder) {
                if (deepCopyToTarget(childId, folderTargetId, true, mappedSourceIds) !=
                    kInvalidNodeId) {
                    copiedAny = true;
                }
            } else if (child.checked && child.status != OrganizerEntryStatus::AlreadyInDatabase &&
                       child.status != OrganizerEntryStatus::Defect) {
                if (deepCopyToTarget(childId, folderTargetId, true, mappedSourceIds) !=
                    kInvalidNodeId) {
                    copiedAny = true;
                }
            }
        }
        return copiedAny ? folderTargetId : kInvalidNodeId;
    }

    // Avoid colliding file names in the same target folder by appending _verN at plan time.
    QString targetName = source.name;
    {
        const QList<qint64> siblings = unsortedChildIds(false, targetParentId);
        int counter = 1;
        while (true) {
            bool nameTaken = false;
            for (const qint64 childId : siblings) {
                const auto child = m_targetNodes.constFind(childId);
                if (child != m_targetNodes.cend() && !child->isFolder &&
                    child->name == targetName) {
                    nameTaken = true;
                    break;
                }
            }
            if (!nameTaken) {
                break;
            }
            const QFileInfo info(source.name);
            targetName = info.completeSuffix().isEmpty()
                             ? QStringLiteral("%1_ver%2").arg(info.completeBaseName()).arg(counter)
                             : QStringLiteral("%1_ver%2.%3")
                                   .arg(info.completeBaseName())
                                   .arg(counter)
                                   .arg(info.completeSuffix());
            ++counter;
            if (counter > 10000) {
                break;
            }
        }
    }

    Node fileNode = source;
    fileNode.id = nextId();
    fileNode.parentId = targetParentId;
    fileNode.name = std::move(targetName);
    fileNode.isFolder = false;
    fileNode.isExistingManaged = false;
    const qint64 fileNodeId = insertNode(false, std::move(fileNode));
    if (mappedSourceIds != nullptr) {
        mappedSourceIds->append(sourceNodeId);
    }
    return fileNodeId;
}

void ImportOrganizerSession::restoreSourcePath(const Node &fileNode) {
    QStringList folderSegments = splitRelativePath(fileNode.sourceDisplayPath);
    QString fileName = fileNode.name;
    if (!folderSegments.isEmpty()) {
        fileName = folderSegments.takeLast();
    } else {
        fileName = QFileInfo(fileNode.absolutePath).fileName();
    }

    const qint64 parentId = ensureFolderPath(true, kRootNodeId, folderSegments);
    Node restored = fileNode;
    restored.id = nextId();
    restored.parentId = folderSegments.isEmpty() ? kRootNodeId : parentId;
    restored.name = std::move(fileName);
    restored.isFolder = false;
    restored.checked = true;
    insertNode(true, std::move(restored));
}

void ImportOrganizerSession::collectPlannedRecursive(qint64 parentId, const QString &relativeDir,
                                                     QList<OrganizerPlannedEntry> &out) const {
    const QList<qint64> children = childIds(false, parentId);
    for (const qint64 childId : children) {
        const auto childIt = m_targetNodes.constFind(childId);
        if (childIt == m_targetNodes.cend()) {
            continue;
        }
        const Node &child = *childIt;
        if (child.isFolder) {
            collectPlannedRecursive(childId, joinRelative(relativeDir, child.name), out);
            continue;
        }
        OrganizerPlannedEntry entry;
        entry.absolutePath = child.absolutePath;
        entry.importRoot = child.importRoot;
        entry.sourceRelativePath = joinRelative(relativeDir, child.name);
        entry.fileHash = child.fileHash;
        out.append(std::move(entry));
    }
}

void ImportOrganizerSession::buildFlat(bool sourceSide, qint64 parentId, int depth,
                                       QList<FlatRow> &out) const {
    const QList<qint64> children = childIds(sourceSide, parentId);
    for (const qint64 childId : children) {
        const Node *child = nullptr;
        if (sourceSide) {
            const auto it = m_sourceNodes.constFind(childId);
            child = it == m_sourceNodes.cend() ? nullptr : &(*it);
        } else {
            child = nodeById(childId);
        }
        if (child == nullptr) {
            continue;
        }

        if (sourceSide) {
            if (child->isFolder) {
                if (!subtreeHasVisibleContent(true, childId)) {
                    continue;
                }
            } else if (!nodeMatchesFilter(*child)) {
                continue;
            }
        }

        FlatRow row;
        row.nodeId = child->id;
        row.parentId = child->parentId;
        row.depth = depth;
        row.name = child->name;
        row.isFolder = child->isFolder;
        row.isExistingManaged = child->isExistingManaged;
        row.checked = child->checked;
        row.expanded = child->expanded;
        row.hasChildren = hasChildren(sourceSide, childId);
        row.status = child->status;
        row.absolutePath = child->absolutePath;
        row.statusLabel = child->isFolder ? QString() : statusLabelFor(child->status);
        out.append(std::move(row));

        if (child->isFolder && child->expanded) {
            buildFlat(sourceSide, childId, depth + 1, out);
        }
    }
}

bool ImportOrganizerSession::nodeMatchesFilter(const Node &node) const {
    if (!m_searchText.isEmpty() &&
        !node.name.contains(m_searchText, Qt::CaseInsensitive) &&
        !node.sourceDisplayPath.contains(m_searchText, Qt::CaseInsensitive)) {
        return false;
    }

    switch (m_filterMode) {
    case OrganizerFilterMode::All:
        return node.status != OrganizerEntryStatus::AlreadyInDatabase;
    case OrganizerFilterMode::Duplicates:
        return node.status == OrganizerEntryStatus::DuplicateInBatch;
    case OrganizerFilterMode::Errors:
        return node.status == OrganizerEntryStatus::Defect;
    }
    return true;
}

bool ImportOrganizerSession::subtreeHasVisibleContent(bool sourceSide, qint64 nodeId) const {
    const QList<qint64> children = unsortedChildIds(sourceSide, nodeId);
    for (const qint64 childId : children) {
        const Node *child = nullptr;
        if (sourceSide) {
            const auto it = m_sourceNodes.constFind(childId);
            child = it == m_sourceNodes.cend() ? nullptr : &(*it);
        } else {
            child = nodeById(childId);
        }
        if (child == nullptr) {
            continue;
        }
        if (child->isFolder) {
            if (subtreeHasVisibleContent(sourceSide, childId)) {
                return true;
            }
        } else if (nodeMatchesFilter(*child)) {
            return true;
        }
    }
    return false;
}

QString ImportOrganizerSession::statusLabelFor(OrganizerEntryStatus status) {
    switch (status) {
    case OrganizerEntryStatus::Ready:
        return {};
    case OrganizerEntryStatus::DuplicateInBatch:
        return QStringLiteral("duplicate");
    case OrganizerEntryStatus::AlreadyInDatabase:
        return QStringLiteral("in database");
    case OrganizerEntryStatus::Defect:
        return QStringLiteral("error");
    }
    return {};
}
