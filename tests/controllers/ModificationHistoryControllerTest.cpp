#include <QSharedPointer>
#include <QtTest>

#include "controllers/ModificationHistoryController.hpp"
#include "model/ModelElementsFactory.hpp"
#include "model/StateMachineModel.hpp"
#include "model/elements/ModelRootState.hpp"
#include "model/elements/RegularState.hpp"
#include "model/elements/Transition.hpp"

namespace {

QSharedPointer<model::RegularState> addState(const QSharedPointer<model::StateMachineModel>& model, const QString& name) {
    auto state = model::ModelElementsFactory::createUniqueState(model::StateType::REGULAR, model->idGenerator())
                     .dynamicCast<model::RegularState>();

    state->setName(name);
    model->root()->addChildState(state);
    return state;
}

// Adds a state inside a history transaction, the way ProjectController does it.
void addStateInTransaction(ModificationHistoryController& history,
                           const QSharedPointer<model::StateMachineModel>& model,
                           const QString& name) {
    history.beginTransaction("add " + name);
    auto state = addState(model, name);
    history.onModelEntityAdded(model->root()->id(), state->id());
    history.commitTransaction();
}

int childStateCount(const QSharedPointer<model::StateMachineModel>& model) {
    int count = 0;

    model->root()->forEachChildElement(
        [&count](QSharedPointer<model::StateMachineEntity>, QSharedPointer<model::StateMachineEntity> entity) {
            if (entity->type() == model::StateMachineEntity::Type::State) {
                ++count;
            }
            return true;
        },
        1,
        false);
    return count;
}

bool hasState(const QSharedPointer<model::StateMachineModel>& model, const QString& name) {
    return model->root()->findChildStateByName(name) != nullptr;
}

}  // namespace

class ModificationHistoryControllerTest : public QObject {
    Q_OBJECT

private slots:
    void NothingToUndoInitially();
    void CommitCreatesUndoFrame();
    void CleanTransactionCreatesNoFrame();
    void CancelledTransactionCreatesNoFrame();
    void UndoRestoresPreviousSnapshot();
    void RedoReappliesSnapshot();
    void UndoPastBeginningIsHarmless();
    void RedoPastEndIsHarmless();
    void NewEditAfterUndoDropsRedoFrames();
    void TransitionSurvivesUndoRedo();
    void RestoreDoesNotMarkTransactionDirty();
};

void ModificationHistoryControllerTest::NothingToUndoInitially() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    QVERIFY(!history.canUndo());
    QVERIFY(!history.canRedo());
    QVERIFY(!history.transactionActive());
    QVERIFY(!history.undo());
    QVERIFY(!history.redo());
}

void ModificationHistoryControllerTest::CommitCreatesUndoFrame() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    addStateInTransaction(history, model, "A");

    QVERIFY(history.canUndo());
    QVERIFY(!history.canRedo());
    QVERIFY(!history.transactionActive());
}

void ModificationHistoryControllerTest::CleanTransactionCreatesNoFrame() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    history.beginTransaction("nothing");
    QVERIFY(history.transactionActive());
    history.commitTransaction();

    QVERIFY(!history.transactionActive());
    QVERIFY(!history.canUndo());
}

void ModificationHistoryControllerTest::CancelledTransactionCreatesNoFrame() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    history.beginTransaction("cancel me");
    history.markChanged(1);
    history.cancelTransaction();
    history.commitTransaction();  // no active transaction any more

    QVERIFY(!history.transactionActive());
    QVERIFY(!history.canUndo());
}

void ModificationHistoryControllerTest::UndoRestoresPreviousSnapshot() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    addStateInTransaction(history, model, "A");
    addStateInTransaction(history, model, "B");
    QCOMPARE(childStateCount(model), 2);

    QVERIFY(history.undo());
    QVERIFY(hasState(model, "A"));
    QVERIFY(!hasState(model, "B"));
    QCOMPARE(childStateCount(model), 1);

    QVERIFY(history.undo());
    QCOMPARE(childStateCount(model), 0);
    QVERIFY(!history.canUndo());
}

void ModificationHistoryControllerTest::RedoReappliesSnapshot() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    addStateInTransaction(history, model, "A");
    addStateInTransaction(history, model, "B");
    QVERIFY(history.undo());
    QVERIFY(history.canRedo());

    QVERIFY(history.redo());
    QVERIFY(hasState(model, "A"));
    QVERIFY(hasState(model, "B"));
    QVERIFY(!history.canRedo());
    QVERIFY(history.canUndo());
}

void ModificationHistoryControllerTest::UndoPastBeginningIsHarmless() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    addStateInTransaction(history, model, "A");
    QVERIFY(history.undo());
    QVERIFY(!history.undo());
    QVERIFY(!history.undo());

    QVERIFY(!history.canUndo());
    QVERIFY(history.canRedo());
    QCOMPARE(childStateCount(model), 0);
    QVERIFY(history.redo());
    QVERIFY(hasState(model, "A"));
}

void ModificationHistoryControllerTest::RedoPastEndIsHarmless() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    addStateInTransaction(history, model, "A");
    QVERIFY(!history.redo());
    QVERIFY(hasState(model, "A"));
}

void ModificationHistoryControllerTest::NewEditAfterUndoDropsRedoFrames() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    addStateInTransaction(history, model, "A");
    addStateInTransaction(history, model, "B");
    QVERIFY(history.undo());
    QVERIFY(history.canRedo());

    addStateInTransaction(history, model, "C");

    QVERIFY(!history.canRedo());
    QVERIFY(!history.redo());
    QVERIFY(hasState(model, "A"));
    QVERIFY(hasState(model, "C"));
    QVERIFY(!hasState(model, "B"));

    // history is now: empty -> A -> A+C
    QVERIFY(history.undo());
    QVERIFY(!hasState(model, "C"));
    QVERIFY(history.undo());
    QCOMPARE(childStateCount(model), 0);
    QVERIFY(!history.undo());
}

/**
 * Regression (0.25.1): every transition vanished after undo because the snapshot copy created
 * transitions without ids and the view rebuild then dropped them.
 */
void ModificationHistoryControllerTest::TransitionSurvivesUndoRedo() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    auto a = addState(model, "A");
    auto b = addState(model, "B");

    history.beginTransaction("add transition");
    auto transition = model::ModelElementsFactory::createUniqueTransition(a, b, model->idGenerator());
    QVERIFY(transition);
    history.onModelEntityAdded(a->id(), transition->id());
    history.commitTransaction();

    addStateInTransaction(history, model, "C");

    auto checkTransition = [&model]() {
        auto restoredA = model->root()->findChildStateByName("A");
        QVERIFY(restoredA);

        QList<QSharedPointer<model::Transition>> transitions;
        restoredA->forEachChildElement(
            [&transitions](QSharedPointer<model::StateMachineEntity>, QSharedPointer<model::StateMachineEntity> entity) {
                if (entity->type() == model::StateMachineEntity::Type::Transition) {
                    transitions.push_back(entity.dynamicCast<model::Transition>());
                }
                return true;
            },
            1,
            false);

        QCOMPARE(transitions.size(), 1);
        QVERIFY2(transitions.first()->id() != model::INVALID_MODEL_ID, "restored transition must have a valid id");
        QVERIFY(transitions.first()->source());
        QVERIFY(transitions.first()->target());
        QCOMPARE(transitions.first()->source()->name(), QString("A"));
        QCOMPARE(transitions.first()->target()->name(), QString("B"));
    };

    QVERIFY(history.undo());  // removes C, transition must stay
    QVERIFY(!hasState(model, "C"));
    checkTransition();

    QVERIFY(history.redo());  // restores C, transition must stay
    QVERIFY(hasState(model, "C"));
    checkTransition();
}

void ModificationHistoryControllerTest::RestoreDoesNotMarkTransactionDirty() {
    auto model = QSharedPointer<model::StateMachineModel>::create("M");
    ModificationHistoryController history(model);

    addStateInTransaction(history, model, "A");
    QVERIFY(history.undo());
    QVERIFY(!history.isRestoring());

    // a transaction opened after undo that changes nothing must not create a frame
    history.beginTransaction("noop");
    history.commitTransaction();
    QVERIFY(history.canRedo());
}

int runModificationHistoryControllerTest(int argc, char** argv) {
    ModificationHistoryControllerTest tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "ModificationHistoryControllerTest.moc"
