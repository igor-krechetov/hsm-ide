#include <QApplication>
#include <QGraphicsScene>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "controllers/ProjectController.hpp"
#include "model/elements/StateMachineEntity.hpp"
#include "view/elements/HsmTransition.hpp"
#include "view/elements/private/HsmConnectableElement.hpp"
#include "view/elements/private/HsmElement.hpp"
#include "view/models/StateMachineTreeModel.hpp"
#include "view/widgets/HsmGraphicsView.hpp"

#ifndef HSM_IDE_TEST_SCXML_ROOT_DEFAULT
#define HSM_IDE_TEST_SCXML_ROOT_DEFAULT "tests/data/scxml"
#endif

namespace {

struct EntityInfo {
    model::EntityID_t id = model::INVALID_MODEL_ID;
    model::EntityID_t parentId = model::INVALID_MODEL_ID;
    model::StateMachineEntity::Type type = model::StateMachineEntity::Type::Invalid;
    QString name;
};

/**
 * Walks the controller's tree model (its public view of the data model) and returns every
 * entity except the model root.
 */
QList<EntityInfo> modelEntities(ProjectController& controller) {
    QList<EntityInfo> result;
    auto* tree = controller.hsmStructureModel();

    std::function<void(const QModelIndex&, model::EntityID_t, bool)> walk;
    walk = [&](const QModelIndex& index, model::EntityID_t parentId, bool isRoot) {
        auto entity = tree->entiryFromIndex(index);

        if (entity) {
            if (!isRoot) {
                EntityInfo info;
                info.id = entity->id();
                info.parentId = parentId;
                info.type = entity->type();
                info.name = tree->data(index, Qt::DisplayRole).toString();
                result.push_back(info);
            }

            for (int row = 0; row < tree->rowCount(index); ++row) {
                walk(tree->index(row, 0, index), entity->id(), false);
            }
        }
    };

    walk(tree->index(0, 0, QModelIndex()), model::INVALID_MODEL_ID, true);
    return result;
}

QSet<model::EntityID_t> modelIds(ProjectController& controller) {
    QSet<model::EntityID_t> ids;

    for (const auto& info : modelEntities(controller)) {
        ids.insert(info.id);
    }

    return ids;
}

QList<model::EntityID_t> idsOfType(ProjectController& controller, model::StateMachineEntity::Type type) {
    QList<model::EntityID_t> ids;

    for (const auto& info : modelEntities(controller)) {
        if (info.type == type) {
            ids.push_back(info.id);
        }
    }

    return ids;
}

EntityInfo findInfo(ProjectController& controller, model::EntityID_t id) {
    for (const auto& info : modelEntities(controller)) {
        if (info.id == id) {
            return info;
        }
    }

    return EntityInfo();
}

QSet<model::EntityID_t> viewIds(const QGraphicsScene& scene) {
    QSet<model::EntityID_t> ids;

    for (QGraphicsItem* item : scene.items()) {
        if (auto* element = dynamic_cast<view::HsmElement*>(item)) {
            ids.insert(element->modelId());
        }
    }

    return ids;
}

}  // namespace

class ProjectControllerTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void NewProjectIsEmptyAndNotModified();
    void DropAddsStateToModelAndView();
    void DropIntoParentCreatesNestedState();
    void DropOfUnknownTypeIsIgnored();
    void ConnectingElementsAddsTransitionToModelAndView();
    void DeleteCompositeStateLeavesNoStaleViewElements();
    void DeleteStateRemovesItsTransitions();
    void MoveStateIntoOwnDescendantIsRejected();
    void MoveStateToAnotherParentUpdatesModelAndView();
    void UndoRedoKeepsViewAndModelConsistent();
    void UndoRedoPreservesTransition();
    void NewEditAfterUndoDisablesRedo();
    void ModifiedFlagAndProjectModelChangedSignal();
    void ImportBuildsViewAndIsNotModified();
    void ImportOfMissingFileFails();
    void ExportClearsModifiedAndSetsPath();
    void CopyPasteDuplicatesStates();

private:
    void createController();
    void expectViewMatchesModel();
    model::EntityID_t dropState(const QPointF& pos, model::EntityID_t parentId = model::INVALID_MODEL_ID);
    void connectStates(model::EntityID_t from, model::EntityID_t to);

    QGraphicsScene* mScene = nullptr;
    HsmGraphicsView* mView = nullptr;
    QSharedPointer<ProjectController> mController;
};

void ProjectControllerTest::init() {
    mScene = new QGraphicsScene();
    mView = new HsmGraphicsView();
    mView->setScene(mScene);
    createController();
}

void ProjectControllerTest::cleanup() {
    mController.reset();
    delete mView;
    delete mScene;
    mView = nullptr;
    mScene = nullptr;
}

void ProjectControllerTest::createController() {
    mController = QSharedPointer<ProjectController>::create("test-project");
    mController->registerView(mView);
}

void ProjectControllerTest::expectViewMatchesModel() {
    QCOMPARE(viewIds(*mScene), modelIds(*mController));
}

model::EntityID_t ProjectControllerTest::dropState(const QPointF& pos, model::EntityID_t parentId) {
    const QSet<model::EntityID_t> before = modelIds(*mController);

    mController->handleViewDropEvent("state", pos, parentId);

    const QSet<model::EntityID_t> added = modelIds(*mController) - before;

    if (added.size() != 1) {
        return model::INVALID_MODEL_ID;
    }

    return *added.begin();
}

void ProjectControllerTest::connectStates(model::EntityID_t from, model::EntityID_t to) {
    auto* source = dynamic_cast<view::HsmConnectableElement*>(mView->findHsmElement(from).data());

    QVERIFY(source != nullptr);
    // the same signal the view emits when the user finishes dragging a connection arrow
    emit source->elementConnected(from, to);
}

void ProjectControllerTest::NewProjectIsEmptyAndNotModified() {
    QVERIFY(!mController->isModified());
    QCOMPARE(mController->id(), QString("test-project"));
    QCOMPARE(mController->name(), QString("Untitled"));
    QVERIFY(mController->modelPath().isEmpty());
    QVERIFY(!mController->canUndo());
    QVERIFY(!mController->canRedo());
    QVERIFY(!mController->undo());
    QVERIFY(!mController->redo());
    QVERIFY(modelEntities(*mController).isEmpty());
    QVERIFY(mController->view() == mView);
    QVERIFY(mController->hsmEntityViewModel() != nullptr);
}

void ProjectControllerTest::DropAddsStateToModelAndView() {
    const auto id = dropState(QPointF(40, 40));

    QVERIFY(id != model::INVALID_MODEL_ID);
    QCOMPARE(modelEntities(*mController).size(), 1);
    QVERIFY(!mView->findHsmElement(id).isNull());
    expectViewMatchesModel();
    QVERIFY(mController->canUndo());
}

void ProjectControllerTest::DropIntoParentCreatesNestedState() {
    const auto parent = dropState(QPointF(20, 20));
    const auto child = dropState(QPointF(10, 30), parent);

    QVERIFY(parent != model::INVALID_MODEL_ID);
    QVERIFY(child != model::INVALID_MODEL_ID);
    QCOMPARE(findInfo(*mController, child).parentId, parent);
    QVERIFY(!mView->findHsmElement(child).isNull());
    QVERIFY(mView->findHsmElement(child)->hsmParentItem() == mView->findHsmElement(parent));
    expectViewMatchesModel();
}

void ProjectControllerTest::DropOfUnknownTypeIsIgnored() {
    QTest::ignoreMessage(QtCriticalMsg, QRegularExpression("Unsupported element type"));
    mController->handleViewDropEvent("nonsense", QPointF(0, 0), model::INVALID_MODEL_ID);

    QVERIFY(modelEntities(*mController).isEmpty());
    expectViewMatchesModel();
}

void ProjectControllerTest::ConnectingElementsAddsTransitionToModelAndView() {
    const auto a = dropState(QPointF(20, 20));
    const auto b = dropState(QPointF(300, 20));

    connectStates(a, b);

    const auto transitions = idsOfType(*mController, model::StateMachineEntity::Type::Transition);

    QCOMPARE(transitions.size(), 1);
    QCOMPARE(findInfo(*mController, transitions.first()).parentId, a);
    QVERIFY(!mView->findHsmTransition(transitions.first()).isNull());
    expectViewMatchesModel();
}

/**
 * Regression (0.25.2): deleting a state with nested states crashed in refreshOverlapWarnings(),
 * because the view kept null entries for children destroyed together with their parent.
 */
void ProjectControllerTest::DeleteCompositeStateLeavesNoStaleViewElements() {
    const auto other = dropState(QPointF(400, 20));
    const auto parent = dropState(QPointF(20, 20));
    const auto child = dropState(QPointF(10, 30), parent);
    const auto grandChild = dropState(QPointF(5, 30), child);

    QVERIFY(other != model::INVALID_MODEL_ID);
    QVERIFY(grandChild != model::INVALID_MODEL_ID);
    expectViewMatchesModel();

    mController->handleDeleteElements({parent});

    const auto remaining = modelIds(*mController);
    QCOMPARE(remaining, QSet<model::EntityID_t>{other});
    QVERIFY(mView->findHsmElement(parent).isNull());
    QVERIFY(mView->findHsmElement(child).isNull());
    QVERIFY(mView->findHsmElement(grandChild).isNull());
    QVERIFY(!mView->findHsmElement(other).isNull());
    expectViewMatchesModel();

    // the view must stay usable: further edits and a full warning refresh must not touch dead items
    mView->refreshViewWarnings();
    const auto another = dropState(QPointF(20, 200));
    QVERIFY(another != model::INVALID_MODEL_ID);
    expectViewMatchesModel();
}

void ProjectControllerTest::DeleteStateRemovesItsTransitions() {
    const auto a = dropState(QPointF(20, 20));
    const auto b = dropState(QPointF(300, 20));

    connectStates(a, b);
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::Transition).size(), 1);

    mController->handleDeleteElements({a});

    QCOMPARE(modelIds(*mController), QSet<model::EntityID_t>{b});
    expectViewMatchesModel();
}

/**
 * Regression (0.25.2): moving a state into its own descendant caused a stack overflow.
 */
void ProjectControllerTest::MoveStateIntoOwnDescendantIsRejected() {
    const auto parent = dropState(QPointF(20, 20));
    const auto child = dropState(QPointF(10, 30), parent);
    const auto grandChild = dropState(QPointF(5, 30), child);
    const auto rootId = findInfo(*mController, parent).parentId;
    const auto hierarchyBefore = modelEntities(*mController);

    mController->handleViewMoveEvent(parent, child);
    mController->handleViewMoveEvent(parent, grandChild);
    mController->handleViewMoveEvent(parent, parent);

    QCOMPARE(findInfo(*mController, parent).parentId, rootId);
    QCOMPARE(findInfo(*mController, child).parentId, parent);
    QCOMPARE(findInfo(*mController, grandChild).parentId, child);
    const auto hierarchyAfter = modelEntities(*mController);
    QCOMPARE(hierarchyAfter.size(), hierarchyBefore.size());
    for (int i = 0; i < hierarchyAfter.size(); ++i) {
        QCOMPARE(hierarchyAfter[i].id, hierarchyBefore[i].id);
        QCOMPARE(hierarchyAfter[i].parentId, hierarchyBefore[i].parentId);
    }
    QVERIFY(mView->findHsmElement(child)->hsmParentItem() == mView->findHsmElement(parent));
    expectViewMatchesModel();
}

void ProjectControllerTest::MoveStateToAnotherParentUpdatesModelAndView() {
    const auto a = dropState(QPointF(20, 20));
    const auto b = dropState(QPointF(400, 20));
    const auto child = dropState(QPointF(10, 30), a);

    mController->handleViewMoveEvent(child, b);

    QCOMPARE(findInfo(*mController, child).parentId, b);
    QVERIFY(mView->findHsmElement(child)->hsmParentItem() == mView->findHsmElement(b));
    expectViewMatchesModel();
}

void ProjectControllerTest::UndoRedoKeepsViewAndModelConsistent() {
    const auto a = dropState(QPointF(20, 20));
    const auto b = dropState(QPointF(300, 20));
    const auto child = dropState(QPointF(10, 30), a);

    QVERIFY(a != model::INVALID_MODEL_ID);
    QVERIFY(b != model::INVALID_MODEL_ID);
    QVERIFY(child != model::INVALID_MODEL_ID);
    QCOMPARE(modelEntities(*mController).size(), 3);

    QVERIFY(mController->undo());  // removes child
    QCOMPARE(modelEntities(*mController).size(), 2);
    expectViewMatchesModel();
    QVERIFY(mController->canRedo());

    QVERIFY(mController->undo());  // removes b
    QCOMPARE(modelEntities(*mController).size(), 1);
    expectViewMatchesModel();

    QVERIFY(mController->undo());  // removes a
    QVERIFY(modelEntities(*mController).isEmpty());
    expectViewMatchesModel();
    QVERIFY(!mController->canUndo());
    QVERIFY(!mController->undo());

    QVERIFY(mController->redo());
    QVERIFY(mController->redo());
    QVERIFY(mController->redo());
    QCOMPARE(modelEntities(*mController).size(), 3);
    expectViewMatchesModel();
    QVERIFY(!mController->canRedo());
    QVERIFY(!mController->redo());

    // nesting is restored together with the elements
    const auto states = idsOfType(*mController, model::StateMachineEntity::Type::State);
    const auto rootId = findInfo(*mController, a).parentId;
    int nested = 0;

    for (const auto id : states) {
        if (findInfo(*mController, id).parentId != rootId) {
            ++nested;
        }
    }

    QCOMPARE(nested, 1);
}

/**
 * Regression (0.25.1): all transitions disappeared from the view after an undo.
 */
void ProjectControllerTest::UndoRedoPreservesTransition() {
    const auto a = dropState(QPointF(20, 20));
    const auto b = dropState(QPointF(300, 20));

    connectStates(a, b);
    dropState(QPointF(20, 300));
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::Transition).size(), 1);

    QVERIFY(mController->undo());  // removes the third state only
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::Transition).size(), 1);
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::State).size(), 2);
    expectViewMatchesModel();

    const auto transitionId = idsOfType(*mController, model::StateMachineEntity::Type::Transition).first();
    QVERIFY2(transitionId != model::INVALID_MODEL_ID, "restored transition must have a valid id");
    QVERIFY(!mView->findHsmTransition(transitionId).isNull());

    QVERIFY(mController->redo());
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::Transition).size(), 1);
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::State).size(), 3);
    QVERIFY(idsOfType(*mController, model::StateMachineEntity::Type::Transition).first() != model::INVALID_MODEL_ID);
    expectViewMatchesModel();
}

void ProjectControllerTest::NewEditAfterUndoDisablesRedo() {
    dropState(QPointF(20, 20));
    dropState(QPointF(300, 20));

    QVERIFY(mController->undo());
    QVERIFY(mController->canRedo());

    dropState(QPointF(20, 300));
    QVERIFY(!mController->canRedo());
    QCOMPARE(modelEntities(*mController).size(), 2);
    expectViewMatchesModel();
}

void ProjectControllerTest::ModifiedFlagAndProjectModelChangedSignal() {
    QSignalSpy spy(mController.data(), &ProjectController::projectModelChanged);

    QVERIFY(!mController->isModified());
    dropState(QPointF(20, 20));

    QVERIFY(mController->isModified());
    QVERIFY(spy.count() > 0);
    QCOMPARE(spy.last().first().value<QPointer<ProjectController>>().data(), mController.data());
}

void ProjectControllerTest::ImportBuildsViewAndIsNotModified() {
    const QString path = QString(HSM_IDE_TEST_SCXML_ROOT_DEFAULT) + "/substates.scxml";
    QSignalSpy spy(mController.data(), &ProjectController::projectModelChanged);

    QVERIFY(mController->importModel(path));

    QCOMPARE(mController->modelPath(), path);
    QCOMPARE(mController->name(), QString("SubstateMachine"));
    QVERIFY(!mController->isModified());
    QVERIFY(spy.count() > 0);
    // Parent, ChildA, ChildB, GrandChild
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::State).size(), 4);
    expectViewMatchesModel();
}

void ProjectControllerTest::ImportOfMissingFileFails() {
    QTest::ignoreMessage(QtCriticalMsg, QRegularExpression("Failed to open file for reading"));
    QVERIFY(!mController->importModel("/nonexistent/dir/missing.scxml"));
    QVERIFY(mController->lastImportReport().hasErrors());
    QVERIFY(mController->modelPath().isEmpty());
}

void ProjectControllerTest::ExportClearsModifiedAndSetsPath() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("out.scxml");

    dropState(QPointF(20, 20));
    QVERIFY(mController->isModified());

    QVERIFY(mController->exportModel(path));
    QVERIFY(!mController->isModified());
    QCOMPARE(mController->modelPath(), path);
    QVERIFY(QFileInfo::exists(path));

    // round trip into a fresh controller
    QGraphicsScene scene2;
    HsmGraphicsView view2;
    view2.setScene(&scene2);
    auto second = QSharedPointer<ProjectController>::create("second");
    second->registerView(&view2);
    QVERIFY(second->importModel(path));
    QCOMPARE(idsOfType(*second, model::StateMachineEntity::Type::State).size(), 1);
}

void ProjectControllerTest::CopyPasteDuplicatesStates() {
    const auto a = dropState(QPointF(20, 20));
    const auto child = dropState(QPointF(10, 30), a);

    const QString scxml = mController->serializeElementsToScxml({a});
    QVERIFY(!scxml.isEmpty());

    QVERIFY(mController->pasteScxmlElements(scxml));
    // original parent + child, and a pasted copy of both
    QCOMPARE(idsOfType(*mController, model::StateMachineEntity::Type::State).size(), 4);
    QVERIFY(modelIds(*mController).contains(child));
    expectViewMatchesModel();

    QVERIFY(!mController->pasteScxmlElements(QString()));
}

int runProjectControllerTest(int argc, char** argv) {
    QApplication app(argc, argv);
    ProjectControllerTest tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "ProjectControllerTest.moc"
