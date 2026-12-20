#include <QtTest>

#include <QApplication>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSceneHoverEvent>
#include <QLoggingCategory>
#include <QRandomGenerator>
#include <QString>

#include "model/ModelElementsFactory.hpp"
#include "model/StateMachineModel.hpp"
#include "model/elements/ModelRootState.hpp"
#include "model/elements/RegularState.hpp"
#include "view/elements/HsmStateElement.hpp"
#include "view/models/StateMachineTreeModel.hpp"
#include "view/theme/ThemeManager.hpp"
#include "view/widgets/HsmGraphicsView.hpp"

namespace {
QStringList gCapturedMessages;
QtMessageHandler gPreviousHandler = nullptr;

void captureHandler(QtMsgType type, const QMessageLogContext&, const QString& msg) {
    if (type != QtDebugMsg) {
        gCapturedMessages.append(msg);
    }
}

// Captures warning/critical messages even when the test runner disables them via QT_LOGGING_RULES
struct MessageCapture {
    MessageCapture() {
        gCapturedMessages.clear();
        // QT_LOGGING_RULES (set by TestMain) takes precedence over setFilterRules(), so use a filter
        mPrevFilter = QLoggingCategory::installFilter(enableWarnings);
        gPreviousHandler = qInstallMessageHandler(captureHandler);
    }
    ~MessageCapture() {
        qInstallMessageHandler(gPreviousHandler);
        QLoggingCategory::installFilter(mPrevFilter);
    }
    static void enableWarnings(QLoggingCategory* category) {
        category->setEnabled(QtWarningMsg, true);
        category->setEnabled(QtCriticalMsg, true);
    }
    QLoggingCategory::CategoryFilter mPrevFilter = nullptr;
};
}  // namespace

class HsmGraphicsViewTest : public QObject {
    Q_OBJECT

private slots:
    void snapToGrid();
    void PropertyFirstElementOnEmptyDocumentStaysPut();
    void DeletingCompositeStateWithChildrenDoesNotCrashWarningsRefresh();
    void TreeModelWithOptionalTransitionsLogsNoCritical();
    void ConnectionArrowsTeardownLogsNoSceneWarnings();
};

void HsmGraphicsViewTest::snapToGrid() {
    /*

     A---|---W---|---B
     |       |       |
     |   -   6   -   |
     |     1 | 2     |
     Q---5---0---7---E
     |     4 | 3     |
     |   -   8   -   |
     |       |       |
     D---|---R---|---C
     0       10       20

      Grid size is 20x20, so points should snap to the nearest multiple of 20.

      0 -> A
      1 -> A
      2 -> B
      3 -> C
      4 -> D

      5 -> A
      6 -> A
      7 -> B
      8 -> D

      Q -> A
      W -> A
      E -> B
      R -> D

      A -> A
      B -> B
      C -> C
      D -> D
    */
    // Test snapping a point to the grid
    // create tests for all use-cases
    const int gridStep = ThemeManager::instance().theme().grid.minorLineStep;

    const QPointF oneUnit(1, 1);

    const QPointF pointA(0, 0);
    const QPointF pointB(gridStep, 0);
    const QPointF pointC(gridStep, gridStep);
    const QPointF pointD(0, gridStep);

    const QPointF point0(gridStep * 0.5, gridStep * 0.5);
    const QPointF point1 = point0 - oneUnit;
    const QPointF point2(point0.x() + 1, point0.y() - 1);
    const QPointF point3 = point0 + oneUnit;
    const QPointF point4(point0.x() - 1, point0.y() + 1);

    const QPointF point5(gridStep * 0.25, gridStep * 0.5);
    const QPointF point6(gridStep * 0.5, gridStep * 0.25);
    const QPointF point7(gridStep * 0.75, gridStep * 0.5);
    const QPointF point8(gridStep * 0.5, gridStep * 0.75);

    const QPointF pointQ(0, gridStep * 0.5);
    const QPointF pointW(gridStep * 0.5, 0);
    const QPointF pointE(gridStep, gridStep * 0.5);
    const QPointF pointR(gridStep * 0.5, gridStep);

    QCOMPARE(HsmGraphicsView::alignPointToGrid(point0), pointA);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(point1), pointA);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(point2), pointB);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(point3), pointC);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(point4), pointD);

    QCOMPARE(HsmGraphicsView::alignPointToGrid(point5), pointA);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(point6), pointA);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(point7), pointB);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(point8), pointD);

    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointQ), pointA);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointW), pointA);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointE), pointB);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointR), pointD);

    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointA), pointA);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointB), pointB);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointC), pointC);
    QCOMPARE(HsmGraphicsView::alignPointToGrid(pointD), pointD);
}

/**
 * @brief Property 1: Bug Condition - First element on an empty document stays put.
 *
 * Encodes the Bug Condition from the design: isBugCondition(input) is
 * input.documentIsEmptyBeforeAdd == true (the very first item added to an empty
 * scene). The trigger is deterministic, so the property is scoped to that concrete
 * empty-to-first-item transition while the drop position is varied with
 * QRandomGenerator across near-origin, off-origin and near-diagram-bound positions.
 *
 * For each drop position a fresh HsmGraphicsView is built with a plain scene created
 * exactly as MainWindow::projectOpened does (new QGraphicsScene(), no explicit scene
 * rect, ScrollBarAlwaysOn on both axes). While the scene is empty we record the view's
 * sceneRect() and the view-coordinate mapping of a fixed scene point, add the first
 * item at the drop position, then record the same two values again.
 *
 * Expected Behavior (design Property 1): the sceneRect() is unchanged across the first
 * add, mapFromScene(fixedScenePoint) is unchanged, and the added item's scenePos()
 * equals the requested drop position (no viewport jump).
 *
 * This test MUST FAIL on the unfixed code: with no explicit scene rect Qt derives the
 * scene rect from itemsBoundingRect(), which is degenerate on an empty scene, so adding
 * the first item recomputes the scene rect and shifts the scene-to-view mapping.
 *
 * Validates: Requirements 1.1, 1.2
 */
void HsmGraphicsViewTest::PropertyFirstElementOnEmptyDocumentStaysPut() {
    QRandomGenerator rng(QRandomGenerator::global()->generate());

    // A fixed scene point whose view-coordinate mapping must stay stable across the add.
    const QPointF fixedScenePoint(0.0, 0.0);
    // Size of the first dropped item (independent of the drop position).
    const QSizeF itemSize(60.0, 40.0);

    for (int iteration = 0; iteration < 50; ++iteration) {
        // Vary the drop position across the input space: near-origin, off-origin and
        // near a realistic diagram bound.
        QPointF dropPosition;

        switch (iteration % 3) {
            case 0:
                // Near-origin
                dropPosition = QPointF(rng.bounded(-20, 20), rng.bounded(-20, 20));
                break;
            case 1:
                // Off-origin
                dropPosition = QPointF(rng.bounded(80, 400), rng.bounded(60, 300));
                break;
            default:
                // Near a realistic diagram bound
                dropPosition = QPointF(rng.bounded(-900, 900), rng.bounded(-900, 900));
                break;
        }

        // Build a fresh view + scene exactly as MainWindow::projectOpened does.
        HsmGraphicsView view;
        QGraphicsScene scene;
        view.setScene(&scene);
        view.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        view.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        view.resize(800, 600);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));

        // Bug Condition: the document is empty before the add.
        QVERIFY2(scene.items().isEmpty(),
                 qPrintable(QString("Iteration %1: scene not empty before first add").arg(iteration)));

        // Record state while the scene is empty.
        const QRectF sceneRectBefore = view.sceneRect();
        const QPoint mappingBefore = view.mapFromScene(fixedScenePoint);

        // Add the first item at the generated drop position.
        QGraphicsRectItem* firstItem = new QGraphicsRectItem(QRectF(QPointF(0.0, 0.0), itemSize));
        firstItem->setPos(dropPosition);
        scene.addItem(firstItem);

        // Record the same two values after the first add.
        const QRectF sceneRectAfter = view.sceneRect();
        const QPoint mappingAfter = view.mapFromScene(fixedScenePoint);

        // Assertion: the scene rect must be unchanged across the first add.
        QVERIFY2(sceneRectBefore == sceneRectAfter,
                 qPrintable(QString("Iteration %1 (drop %2,%3): sceneRect changed across first add: "
                                    "before [%4,%5 %6x%7] -> after [%8,%9 %10x%11]")
                                .arg(iteration)
                                .arg(dropPosition.x())
                                .arg(dropPosition.y())
                                .arg(sceneRectBefore.x())
                                .arg(sceneRectBefore.y())
                                .arg(sceneRectBefore.width())
                                .arg(sceneRectBefore.height())
                                .arg(sceneRectAfter.x())
                                .arg(sceneRectAfter.y())
                                .arg(sceneRectAfter.width())
                                .arg(sceneRectAfter.height())));

        // Assertion: the scene-to-view mapping of a fixed scene point must be unchanged.
        QVERIFY2(mappingBefore == mappingAfter,
                 qPrintable(QString("Iteration %1 (drop %2,%3): mapFromScene((0,0)) shifted across first add: "
                                    "before (%4,%5) -> after (%6,%7)")
                                .arg(iteration)
                                .arg(dropPosition.x())
                                .arg(dropPosition.y())
                                .arg(mappingBefore.x())
                                .arg(mappingBefore.y())
                                .arg(mappingAfter.x())
                                .arg(mappingAfter.y())));

        // Assertion: the added item must stay at the requested drop position.
        QVERIFY2(firstItem->scenePos() == dropPosition,
                 qPrintable(QString("Iteration %1: item scenePos (%2,%3) != drop position (%4,%5)")
                                .arg(iteration)
                                .arg(firstItem->scenePos().x())
                                .arg(firstItem->scenePos().y())
                                .arg(dropPosition.x())
                                .arg(dropPosition.y())));
    }
}

int runHsmGraphicsViewTest(int argc, char** argv) {
    QApplication app(argc, argv);

    HsmGraphicsViewTest tc;
    return QTest::qExec(&tc, argc, argv);
}

/**
 * @brief Deleting a composite state must not leave null entries that crash the warnings refresh.
 *
 * The model reports only the parent as deleted; Qt destroys the child items together with the
 * parent item. refreshViewWarnings() (called by the controller afterwards) used to dereference
 * the stale (null) child entries in refreshOverlapWarnings().
 */
void HsmGraphicsViewTest::DeletingCompositeStateWithChildrenDoesNotCrashWarningsRefresh() {
    QGraphicsScene scene;
    HsmGraphicsView view;
    view.setScene(&scene);

    model::StateMachineModel model("Machine");
    auto parentModel = model::ModelElementsFactory::createUniqueState(model::StateType::REGULAR, model.idGenerator()).dynamicCast<model::RegularState>();
    auto childModel = model::ModelElementsFactory::createUniqueState(model::StateType::REGULAR, model.idGenerator()).dynamicCast<model::RegularState>();
    auto siblingModel = model::ModelElementsFactory::createUniqueState(model::StateType::REGULAR, model.idGenerator()).dynamicCast<model::RegularState>();

    view.createHsmElement(parentModel, "state", QPointF(0, 0), QSizeF(400, 300), model::INVALID_MODEL_ID);
    view.createHsmElement(childModel, "state", QPointF(10, 20), QSizeF(100, 60), parentModel->id());
    view.createHsmElement(siblingModel, "state", QPointF(600, 0), QSizeF(200, 100), model::INVALID_MODEL_ID);

    view.deleteHsmElement(parentModel->id());
    view.refreshViewWarnings();  // crashed (null HsmElement*) before the fix

    QVERIFY(view.findHsmElement(parentModel->id()).isNull());
    QVERIFY(view.findHsmElement(childModel->id()).isNull());
    QVERIFY(!view.findHsmElement(siblingModel->id()).isNull());
}

/**
 * @brief Initial/history states without a transition are valid; building the tree must not log errors.
 */
void HsmGraphicsViewTest::TreeModelWithOptionalTransitionsLogsNoCritical() {
    auto model = QSharedPointer<model::StateMachineModel>::create("Machine");
    auto initial = model::ModelElementsFactory::createUniqueState(model::StateType::INITIAL, model->idGenerator());
    auto history = model::ModelElementsFactory::createUniqueState(model::StateType::HISTORY, model->idGenerator());

    model->root()->addChildState(initial);
    model->root()->addChildState(history);

    MessageCapture capture;
    view::StateMachineTreeModel tree(model);

    QVERIFY2(gCapturedMessages.isEmpty(), qPrintable(gCapturedMessages.join("; ")));
}

/**
 * @brief Connection arrows removed from the scene (on move) must not be removed/added twice.
 *
 * Deleting an element after its arrows were hidden used to call QGraphicsScene::removeItem on
 * arrows that were no longer in the scene; showing them again could add them twice.
 */
void HsmGraphicsViewTest::ConnectionArrowsTeardownLogsNoSceneWarnings() {
    QGraphicsScene scene;
    HsmGraphicsView view;
    view.setScene(&scene);

    model::StateMachineModel model("Machine");
    auto stateModel = model::ModelElementsFactory::createUniqueState(model::StateType::REGULAR, model.idGenerator())
                          .dynamicCast<model::RegularState>();
    view::HsmElement* element =
        view.createHsmElement(stateModel, "state", QPointF(100, 100), QSizeF(200, 140), model::INVALID_MODEL_ID);
    QVERIFY(element != nullptr);

    MessageCapture capture;

    auto hoverAtCenter = [&]() {
        QGraphicsSceneHoverEvent ev(QEvent::GraphicsSceneHoverEnter);
        const QPointF center = QPointF(100, 70);
        ev.setPos(center);
        ev.setScenePos(element->mapToScene(center));
        scene.sendEvent(element, &ev);
    };

    const int before = scene.items().size();
    hoverAtCenter();                         // creates the arrows
    QVERIFY2(scene.items().size() > before, "hover must create connection arrows");
    const int withArrows = scene.items().size();
    element->setPos(QPointF(300, 300));      // removes the arrows from the scene
    QVERIFY2(scene.items().size() < withArrows, "moving must remove arrows");
    hoverAtCenter();                         // shows them again
    element->setPos(QPointF(400, 400));      // removes them again
    view.deleteHsmElement(stateModel->id());  // teardown with detached arrows

    QVERIFY2(gCapturedMessages.isEmpty(), qPrintable(gCapturedMessages.join("; ")));
}

#include "HsmGraphicsViewTest.moc"
