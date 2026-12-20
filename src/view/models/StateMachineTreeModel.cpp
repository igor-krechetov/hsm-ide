#include "StateMachineTreeModel.hpp"

#include <QIcon>
#include <QVariant>

#include "model/StateMachineModel.hpp"
#include "model/elements/EntryPoint.hpp"
#include "model/elements/HistoryState.hpp"
#include "model/elements/InitialState.hpp"
#include "model/elements/ModelRootState.hpp"
#include "model/elements/Transition.hpp"
#include "view/elements/HsmElementsFactory.hpp"

namespace view {

StateMachineTreeModel::StateMachineTreeModel(QSharedPointer<model::StateMachineModel> model, QObject* parent)
    : QAbstractItemModel(parent)
    , mModel(model) {
    if (mModel) {
        QObject::connect(mModel.data(), &model::StateMachineModel::modelChanged, this, &StateMachineTreeModel::onModelChanged);
        QObject::connect(mModel.data(),
                         &model::StateMachineModel::modelDataChanged,
                         this,
                         &StateMachineTreeModel::onModelDataChanged);
    }
    setupModelData();
}

StateMachineTreeModel::~StateMachineTreeModel() {
    delete mRootNode;
    mRootNode = nullptr;
}

void StateMachineTreeModel::onModelChanged() {
    if (false == mUpdatingModel) {
        beginResetModel();

        delete mRootNode;
        mRootNode = nullptr;
        setupModelData();

        endResetModel();
    }
}

void StateMachineTreeModel::onModelDataChanged(QWeakPointer<model::StateMachineEntity> entity) {
    // Find the QModelIndex for the changed entity and emit dataChanged for that row
    auto entityPtr = entity.lock();

    if (entityPtr) {
        QModelIndex idx = findModelEntity(entityPtr->id());

        if (idx.isValid()) {
            emit dataChanged(idx, idx, {Qt::DisplayRole});
        }
    }
}

void StateMachineTreeModel::setupModelData() {
    // Build tree from StateMachineModel with root visible
    if (mModel && mModel->root()) {
        mRootNode = new TreeNode();
        mRootNode->entity = mModel->root();
        mRootNode->nodeType = TreeNode::NodeType::Root;
        mRootNode->parent = nullptr;

        // Add children of root state
        addChildrenOfRegularState(mRootNode, mModel->root());
    }
}

StateMachineTreeModel::TreeNode* StateMachineTreeModel::nodeFromIndex(const QModelIndex& index) const {
    if (index.isValid()) {
        return static_cast<TreeNode*>(index.internalPointer());
    }

    return nullptr;
}

QModelIndex StateMachineTreeModel::index(int row, int column, const QModelIndex& parent) const {
    TreeNode* parentNode = nodeFromIndex(parent);
    TreeNode* childNode = nullptr;

    if (nullptr == parentNode) {
        childNode = mRootNode;
    } else {
        childNode = parentNode->children.at(row);
    }

    return createIndex(row, column, childNode);
}

QModelIndex StateMachineTreeModel::parent(const QModelIndex& index) const {
    if (!index.isValid()) {
        return QModelIndex();
    }

    TreeNode* node = nodeFromIndex(index);

    if (!node || !node->parent) {
        return QModelIndex();
    }

    return createIndex(node->parent->row(), 0, node->parent);
}

int StateMachineTreeModel::rowCount(const QModelIndex& parent) const {
    TreeNode* node = nodeFromIndex(parent);

    return (node ? node->children.size() : 1);  // 1 for root element
}

int StateMachineTreeModel::columnCount(const QModelIndex& /*parent*/) const {
    return 1;
}

QVariant StateMachineTreeModel::data(const QModelIndex& index, int role) const {
    QVariant res;

    if (index.isValid()) {
        TreeNode* node = nodeFromIndex(index);

        if (nullptr != node) {
            auto ptrEntity = node->getEntity();

            if (ptrEntity) {
                if (Qt::DisplayRole == role) {
                    // Handle root node specially
                    if (node->isRoot()) {
                        auto state = ptrEntity.dynamicCast<model::State>();

                        if (state) {
                            res = QString("[Model] %1").arg(state->name());
                        } else {
                            qCritical() << "StateMachineTreeModel::data: Root entity is not a State!";
                        }
                    } else if (model::StateMachineEntity::Type::State == node->type()) {
                        auto state = ptrEntity.dynamicCast<model::State>();

                        if (state) {
                            res = state->name();
                        }
                    } else if (model::StateMachineEntity::Type::Transition == node->type()) {
                        auto transition = ptrEntity.dynamicCast<model::Transition>();
                        QString sourceName;
                        QString targetName;

                        if (transition) {
                            if (transition->source()) {
                                sourceName = transition->source()->name();
                            }
                            if (transition->target()) {
                                targetName = transition->target()->name();
                            }

                            res = QString("Transition %1 -> %2").arg(sourceName, targetName);
                        }
                    }
                } else if (Qt::UserRole == role) {
                    if (node->entity) {
                        res = ptrEntity->id();
                    } else {
                        // TODO: error
                    }
                } else if (Qt::DecorationRole == role) {
                    // Icon logic based on type
                    if (node->isRoot()) {
                        // Root node gets a special icon
                        // res = QIcon(":/icons/model.png");
                        // TODO: add icon for root node
                    } else {
                        switch (ptrEntity->type()) {
                            case model::StateMachineEntity::Type::State: {
                                auto state = ptrEntity.dynamicCast<model::State>();
                                if (state) {
                                    QString iconPath = HsmElementsFactory::getStateIcon(state->stateType());

                                    if (iconPath.isEmpty() == false) {
                                        res = QIcon(iconPath);
                                    }
                                }
                                break;
                            }
                            case model::StateMachineEntity::Type::Transition:
                                // res = QIcon(":/icons/transition.png");
                                break;
                            default:
                                // res = QIcon(":/icons/default.png");
                                break;
                        }
                    }
                }
            } else {
                // TODO: error
            }
        }
    }

    return res;
}

Qt::ItemFlags StateMachineTreeModel::flags(const QModelIndex& index) const {
    if (false == index.isValid()) {
        return Qt::NoItemFlags;
    }

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QModelIndex StateMachineTreeModel::findModelEntity(const model::EntityID_t id) const {
    QModelIndex res;
    QModelIndex start = index(0, 0);  // start from top-left
    QModelIndexList matches = match(start,
                                    Qt::UserRole,
                                    QVariant(id),
                                    1,  // only need 1 match
                                    Qt::MatchExactly | Qt::MatchRecursive);

    if (false == matches.isEmpty()) {
        res = matches.first();
    }

    return res;
}

QSharedPointer<model::StateMachineEntity> StateMachineTreeModel::entiryFromIndex(const QModelIndex& index) const {
    QSharedPointer<model::StateMachineEntity> res;
    StateMachineTreeModel::TreeNode* node = nodeFromIndex(index);

    if (nullptr != node) {
        res = node->entity;
    }

    return res;
}

bool StateMachineTreeModel::removeRows(int row, int count, const QModelIndex& parent) {
    qDebug() << "StateMachineTreeModel::removeRows" << row << count;
    bool res = false;

    if (parent.isValid()) {
        QModelIndex idx = index(row, count, parent);
        TreeNode* node = nodeFromIndex(idx);

        if (node && node != mRootNode) {
            mUpdatingModel = true;
            beginRemoveRows(parent, row, row);

            auto ptrEntity = node->getEntity();

            if (ptrEntity) {
                mModel->root()->deleteChild(ptrEntity->id());

                if (node->parent) {
                    node->parent->children.removeAt(row);
                }
            }

            delete node;
            endRemoveRows();
            mUpdatingModel = false;

            res = true;
        }
    }

    return res;
}

// TODO: following entities can have children: RegularState, EntryPoint, InitialState, HistoryState
// modify arg to be of State
void StateMachineTreeModel::addModelEntity(TreeNode* parentNode, const QSharedPointer<model::StateMachineEntity>& entity) {
    if (nullptr != parentNode && entity) {
        TreeNode* childNode = new TreeNode{parentNode, {}, entity};

        parentNode->children.append(childNode);

        if (entity->type() == model::State::Type::State) {
            auto state = entity.dynamicCast<model::State>();

            if (state) {
                switch (state->stateType()) {
                    case model::StateType::REGULAR:
                        addChildrenOfRegularState(childNode, state.dynamicCast<model::RegularState>());
                        break;
                    case model::StateType::ENTRYPOINT:
                        addChildrenOfEntryPoint(childNode, state.dynamicCast<model::EntryPoint>());
                        break;
                    case model::StateType::INITIAL:
                        addChildrenOfInitialState(childNode, state.dynamicCast<model::InitialState>());
                        break;
                    case model::StateType::HISTORY:
                        addChildrenOfHistoryState(childNode, state.dynamicCast<model::HistoryState>());
                        break;
                    default:
                        // TODO: error
                        break;
                }
            } else {
                // TODO: Critical error
            }
        }
    } else {
        qCritical() << "StateMachineTreeModel::addModelEntity: parentNode is null or entity is null!";
    }
}

void StateMachineTreeModel::addChildrenOfRegularState(TreeNode* parentNode, const QSharedPointer<model::RegularState>& state) {
    for (const auto& child : state->childrenEntities()) {
        addModelEntity(parentNode, child);
    }
}

void StateMachineTreeModel::addChildrenOfEntryPoint(TreeNode* parentNode, const QSharedPointer<model::EntryPoint>& state) {
    for (const auto& transition : state->transitions()) {
        addModelEntity(parentNode, transition);
    }
}

void StateMachineTreeModel::addChildrenOfInitialState(TreeNode* parentNode, const QSharedPointer<model::InitialState>& state) {
    // the outgoing transition is optional
    if (state->transition()) {
        addModelEntity(parentNode, state->transition());
    }
}

void StateMachineTreeModel::addChildrenOfHistoryState(TreeNode* parentNode, const QSharedPointer<model::HistoryState>& state) {
    // the default transition is optional
    if (state->defaultTransition()) {
        addModelEntity(parentNode, state->defaultTransition());
    }
}

}  // namespace view
