#include "StateMachineModel.hpp"

#include <QDebug>
#include <QHash>
#include <QSignalBlocker>

#include "ModelElementsFactory.hpp"
#include "elements/ModelRootState.hpp"
#include "elements/RegularState.hpp"
#include "elements/State.hpp"
#include "elements/StateMachineEntity.hpp"
#include "elements/Transition.hpp"

namespace model {

namespace {}

StateMachineModel::StateMachineModel(const QString& name, QObject* parent)
    : QObject(parent) {
    mModelRoot = ModelElementsFactory::createUniqueState(StateType::MODEL_ROOT, mIdGenerator).dynamicCast<ModelRootState>();

    // Subscribe to modelEntityAdded for mModelRoot
    QObject::connect(mModelRoot.data(), &StateMachineEntity::childAdded, this, &StateMachineModel::modelChanged);
    QObject::connect(mModelRoot.data(), &StateMachineEntity::childRemoved, this, &StateMachineModel::modelChanged);
    QObject::connect(mModelRoot.data(), &StateMachineEntity::childAdded, this, &StateMachineModel::modelEntityAdded);
    QObject::connect(mModelRoot.data(), &StateMachineEntity::childRemoved, this, &StateMachineModel::modelEntityDeleted);
    QObject::connect(mModelRoot.data(), &StateMachineEntity::modelDataChanged, this, &StateMachineModel::modelDataChanged);

    setName(name);
}

StateMachineModel::~StateMachineModel() {
    qDebug() << "DELETE: " << this;
}

StateMachineModel& StateMachineModel::operator=(const StateMachineModel& other) {
    qDebug() << "StateMachineModel: copy" << this;
    if (this == &other) {
        return *this;
    }

    if (!other.root() || !mModelRoot) {
        return *this;
    }

    // NOTE: since we are going to make a big update - do not emit small notifications. Clients
    //       are responsible to handle any data changes
    QSignalBlocker blocker(this);
    QHash<const State*, QSharedPointer<State>> copiedStates;

    clearModel();
    setName(other.name());
    mModelRoot->copyEntityData(*other.root());

    copiedStates.insert(other.root().data(), mModelRoot);

    // qDebug() << "pass 1: clone state entities (without parent links)";
    other.root()->forEachChildElement(
        [&](QSharedPointer<StateMachineEntity> parent, QSharedPointer<StateMachineEntity> entity) {
            Q_UNUSED(parent);

            if (entity->type() == StateMachineEntity::Type::State) {
                auto sourceState = entity.dynamicCast<State>();
                auto newState = ModelElementsFactory::cloneStateEntity(sourceState, mIdGenerator);

                if (!newState) {
                    return false;
                }

                newState->copyEntityData(*sourceState);
                copiedStates.insert(sourceState.data(), newState);
            }

            return true;
        },
        StateMachineEntity::DEPTH_INFINITE,
        false);

    // qDebug() << "pass 2: attach states to copied parents";
    other.root()->forEachChildElement(
        [&](QSharedPointer<StateMachineEntity> parent, QSharedPointer<StateMachineEntity> entity) {
            if (entity->type() == StateMachineEntity::Type::State) {
                auto sourceParentState = parent.dynamicCast<State>();
                auto sourceChildState = entity.dynamicCast<State>();

                auto newParent = copiedStates.value(sourceParentState.data()).dynamicCast<RegularState>();
                auto newChild = copiedStates.value(sourceChildState.data());

                if (!newParent || !newChild) {
                    return false;
                }

                newParent->addChildState(newChild);
            }

            return true;
        },
        StateMachineEntity::DEPTH_INFINITE,
        false);

    // qDebug() << "pass 3: clone transitions with remapped src/dst";
    other.root()->forEachChildElement(
        [&](QSharedPointer<StateMachineEntity> parent, QSharedPointer<StateMachineEntity> entity) {
            Q_UNUSED(parent);

            if (entity->type() == StateMachineEntity::Type::Transition) {
                auto sourceTransition = entity.dynamicCast<Transition>();
                auto newSrc = copiedStates.value(sourceTransition->source().data());
                auto newDst = copiedStates.value(sourceTransition->target().data());
                auto newTransition = QSharedPointer<Transition>::create(newSrc, newDst, sourceTransition->event());

                // Assign a fresh id (pass 1 does the same for states via cloneStateEntity). Without
                // this the clone keeps INVALID_MODEL_ID, since copyEntityData() intentionally does not
                // copy the id. Every snapshot/undo restore (restoreSnapshot does *mModel = *snapshot)
                // would then rebuild the view with id-less transitions, which handleModelEntityAdded
                // immediately disconnects - so all transitions vanish on undo. Transitions are
                // referenced by object pointer (src/dst), not by id across the copy, so a fresh id is
                // safe and need not match the source's.
                newTransition->setId(mIdGenerator.generateNextId());
                newTransition->copyEntityData(*sourceTransition);
                newSrc->addChild(newTransition);
            }

            return true;
        },
        StateMachineEntity::DEPTH_INFINITE,
        false);

    blocker.unblock();
    emit modelChanged();
    qDebug() << "--- StateMachineModel: copy done" << this;
    qDebug() << "--- source model";
    other.dump();
    qDebug() << "--- new model after copy";
    dump();
    return *this;
}

QString StateMachineModel::name() const {
    return (mModelRoot ? mModelRoot->name() : QString());
}

void StateMachineModel::setName(const QString& name) {
    if (mModelRoot) {
        mModelRoot->setName(name);
    }
}

bool StateMachineModel::hasStateWithName(const QString& name, const EntityID_t excludeId) const {
    return (mModelRoot ? (mModelRoot->findChildStateByName(name, excludeId) != nullptr) : false);
}

QString StateMachineModel::generateUniqueName(const QString& base) const {
    QString uniqueName = base;

    while (hasStateWithName(uniqueName)) {
        uniqueName += "_copy";
    }

    return uniqueName;
}

QSharedPointer<ModelRootState>& StateMachineModel::root() {
    return mModelRoot;
}

const QSharedPointer<ModelRootState>& StateMachineModel::root() const {
    return mModelRoot;
}

void StateMachineModel::clearModel() {
    qDebug() << "StateMachineModel::clearModel" << this;

    if (mModelRoot) {
        mModelRoot->deleteAllChildren();
    }

    mIdGenerator.reset();
    mIdGenerator.registerRestoredId(mModelRoot->id());
}

EntityIdGenerator& StateMachineModel::idGenerator() {
    return mIdGenerator;
}

const EntityIdGenerator& StateMachineModel::idGenerator() const {
    return mIdGenerator;
}

QSharedPointer<Transition> StateMachineModel::createUniqueTransition(const EntityID_t source, const EntityID_t target) {
    auto from = mModelRoot->findChild(source);
    auto to = mModelRoot->findChild(target);
    // TODO: check for errors
    return ModelElementsFactory::createUniqueTransition(from.dynamicCast<State>(), to.dynamicCast<State>(), mIdGenerator);
}

// TODO: this probably will not work with transitions. decide how transitions will be moved
bool StateMachineModel::moveElement(const EntityID_t elementId, const EntityID_t newParentId) {
    qDebug() << "StateMachineModel::moveElement" << elementId << "->" << newParentId;
    bool moved = false;

    if (elementId != newParentId) {
        QSharedPointer<StateMachineEntity> currentParent = mModelRoot->findParentState(elementId);

        if (currentParent && currentParent->id() != newParentId) {
            QSharedPointer<StateMachineEntity> element = currentParent->findChild(elementId);
            QSharedPointer<RegularState> newParent =
                (mModelRoot->id() == newParentId ? mModelRoot : mModelRoot->findRegularState(newParentId));

            // Moving an element into its own subtree would create a cycle in the hierarchy.
            const auto elementRegular = element.dynamicCast<RegularState>();
            const bool intoOwnSubtree = elementRegular && elementRegular->findRegularState(newParentId);

            if (element && newParent && !intoOwnSubtree) {
                // block model and parent from sending childAdded signals
                QSignalBlocker blockModel(this);
                QSignalBlocker blockParent(currentParent.get());

                newParent->addChild(element);
                currentParent->deleteDirectChild(element);
                moved = true;
            }

            if (true == moved) {
                emit modelChanged();
            }
        }
    }

    return moved;
}

bool StateMachineModel::reconnectElements(const EntityID_t transitionId,
                                          const EntityID_t newFromElementId,
                                          const EntityID_t newToElementId) {
    bool res = false;

    if (mModelRoot) {
        QSharedPointer<model::Transition> transitionPtr = mModelRoot->findTransition(transitionId);

        if (transitionPtr) {
            QSharedPointer<model::State> currentSourceElement = transitionPtr->source();
            QSharedPointer<model::State> newSourceElement = mModelRoot->findState(newFromElementId);

            if (currentSourceElement && (currentSourceElement->id() != newFromElementId)) {
                // Need to move transition to a new parent and change source
                qDebug() << "---- reset old source";
                QSignalBlocker block(currentSourceElement.get());
                currentSourceElement->deleteChild(transitionId);
            }

            if (currentSourceElement != newSourceElement) {
                qDebug() << "---- setSource";
                transitionPtr->setSource(newSourceElement);

                if (newSourceElement) {
                    QSignalBlocker block(newSourceElement.get());
                    newSourceElement->addChild(transitionPtr);
                }
            }
            transitionPtr->setTarget(mModelRoot->findState(newToElementId));
            qDebug() << transitionPtr->sourceId() << transitionPtr->targetId();

            emit modelChanged();
            res = true;
        } else {
            qCritical() << "Failed to find transition with id " << transitionId;
        }
    }

    return res;
}

void StateMachineModel::dump() const {
    int indent = 0;

    mModelRoot->forEachChildElement(
        [&](QSharedPointer<StateMachineEntity> parent, QSharedPointer<StateMachineEntity> entity) {
            if (entity->type() == StateMachineEntity::Type::State) {
                QString stateType;
                QSharedPointer<State> state = entity.dynamicCast<State>();

                switch (state->stateType()) {
                    case StateType::MODEL_ROOT:
                        stateType = "MODEL_ROOT";
                        break;
                    case StateType::INITIAL:
                        stateType = "INITIAL";
                        break;
                    case StateType::REGULAR:
                        stateType = "REGULAR";
                        break;
                    case StateType::ENTRYPOINT:
                        stateType = "ENTRYPOINT";
                        break;
                    case StateType::EXITPOINT:
                        stateType = "EXITPOINT";
                        break;
                    case StateType::FINAL:
                        stateType = "FINAL";
                        break;
                    case StateType::HISTORY:
                        stateType = "HISTORY";
                        break;
                    case StateType::INCLUDE:
                        stateType = "INCLUDE";
                        break;
                    default:
                        stateType = "UNKNOWN";
                        break;
                }

                qDebug() << "[" << stateType << "] id:" << entity->id() << "name:" << entity->getProperty("name").toString();
            } else if (entity->type() == StateMachineEntity::Type::Transition) {
                QSharedPointer<Transition> transition = entity.dynamicCast<Transition>();
                auto sourceState = transition->source();
                auto targetState = transition->target();
                QString sourceName = "<null>";
                QString targetName = "<null>";

                if (sourceState) {
                    sourceName = sourceState->name();
                }
                if (targetState) {
                    targetName = targetState->name();
                }

                qDebug() << "[TRANSITION] id:" << entity->id() << "src:" << sourceName << "[" << transition->sourceId() << "]"
                         << " target:" << targetName << "[" << transition->targetId() << "]"
                         << " event:" << transition->event();
            }
            return true;
        },
        StateMachineEntity::DEPTH_INFINITE,
        false);
}

};  // namespace model
