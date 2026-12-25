#include <QSignalSpy>
#include <QtTest>

#include "model/ModelElementsFactory.hpp"
#include "model/StateMachineModel.hpp"
#include "model/elements/ModelRootState.hpp"
#include "model/elements/RegularState.hpp"
#include "view/models/StateMachineEntityViewModel.hpp"

/**
 * @brief The property panel model must not keep showing (and editing) an entity that is gone.
 *
 * Regression: after deleting a state, or after the selection became empty, the panel kept the last
 * element's properties and a rename still changed the removed state.
 */
class StateMachineEntityViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void SelectedEntityShowsProperties();
    void DeletingSelectedEntityClearsProperties();
    void DeletingAncestorOfSelectedEntityClearsProperties();
    void DeletingOtherEntityKeepsProperties();
    void ModelChangeKeepsPresentEntity();
    void ClearSelectionShowsNothing();
    void SnapshotRestoreRebindsOrClears();

private:
    static QSharedPointer<model::RegularState> addState(const QSharedPointer<model::StateMachineModel>& model,
                                                        const QSharedPointer<model::RegularState>& parent) {
        auto state = model::ModelElementsFactory::createUniqueState(model::StateType::REGULAR, model->idGenerator())
                         .dynamicCast<model::RegularState>();
        parent->addChildState(state);
        return state;
    }
};

void StateMachineEntityViewModelTest::SelectedEntityShowsProperties() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto state = addState(model, model->root());
    view::StateMachineEntityViewModel vm(model);

    QCOMPARE(vm.rowCount(), 0);
    vm.selectEntityById(state->id());
    QVERIFY(vm.rowCount() > 0);
}

void StateMachineEntityViewModelTest::DeletingSelectedEntityClearsProperties() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto state = addState(model, model->root());
    view::StateMachineEntityViewModel vm(model);

    vm.selectEntityById(state->id());
    QVERIFY(vm.rowCount() > 0);

    model->root()->deleteChild(state->id());

    QCOMPARE(vm.rowCount(), 0);
}

void StateMachineEntityViewModelTest::DeletingAncestorOfSelectedEntityClearsProperties() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto parent = addState(model, model->root());
    auto child = addState(model, parent);
    view::StateMachineEntityViewModel vm(model);

    vm.selectEntityById(child->id());
    QVERIFY(vm.rowCount() > 0);

    model->root()->deleteChild(parent->id());

    QCOMPARE(vm.rowCount(), 0);
}

void StateMachineEntityViewModelTest::DeletingOtherEntityKeepsProperties() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto kept = addState(model, model->root());
    auto removed = addState(model, model->root());
    view::StateMachineEntityViewModel vm(model);

    vm.selectEntityById(kept->id());
    const int rows = vm.rowCount();
    model->root()->deleteChild(removed->id());

    QCOMPARE(vm.rowCount(), rows);
}

void StateMachineEntityViewModelTest::ModelChangeKeepsPresentEntity() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto state = addState(model, model->root());
    view::StateMachineEntityViewModel vm(model);

    vm.selectEntityById(state->id());
    const int rows = vm.rowCount();
    emit model->modelChanged();

    QCOMPARE(vm.rowCount(), rows);
}

void StateMachineEntityViewModelTest::ClearSelectionShowsNothing() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto state = addState(model, model->root());
    view::StateMachineEntityViewModel vm(model);

    vm.selectEntityById(state->id());
    QVERIFY(vm.rowCount() > 0);
    vm.selectEntityById(model::INVALID_MODEL_ID);

    QCOMPARE(vm.rowCount(), 0);
}

/**
 * Undo/redo restores a snapshot by copying it into the model, which replaces every entity object.
 * An entity that exists in the snapshot stays shown, one that does not is cleared.
 */
void StateMachineEntityViewModelTest::SnapshotRestoreRebindsOrClears() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto kept = addState(model, model->root());
    auto snapshot = QSharedPointer<model::StateMachineModel>::create("Snapshot");
    *snapshot = *model;  // snapshot without 'added'
    auto added = addState(model, model->root());
    view::StateMachineEntityViewModel vm(model);

    vm.selectEntityById(kept->id());
    const int rows = vm.rowCount();
    *model = *snapshot;
    QCOMPARE(vm.rowCount(), rows);

    auto addedAgain = addState(model, model->root());
    vm.selectEntityById(addedAgain->id());
    QVERIFY(vm.rowCount() > 0);
    *model = *snapshot;
    QCOMPARE(vm.rowCount(), 0);
    Q_UNUSED(added);
}

int runStateMachineEntityViewModelTest(int argc, char** argv) {
    StateMachineEntityViewModelTest tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "StateMachineEntityViewModelTest.moc"
