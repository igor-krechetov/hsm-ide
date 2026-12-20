#include "HsmConnectableElement.hpp"

#include <QApplication>
#include <QEvent>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>

#include "ElementBoundaryGripItem.hpp"

namespace view {

// HsmConnectableElementEventFilter::HsmConnectableElementEventFilter(HsmConnectableElement* parent) : QObject(parent),
// mElement(parent) {}

HsmConnectableElement::HsmConnectableElement(const HsmElementType elementType, const QSizeF& size)
    : HsmElement(elementType, size) {
    qDebug() << "CREATE: HsmConnectableElement: " << this;
}

HsmConnectableElement::~HsmConnectableElement() {
    qDebug() << "DELETE " << this;

    for (const auto& direction : mArrows.keys()) {
        // arrows hidden earlier were already removed from the scene
        if (scene() && (mArrows[direction]->scene() == scene())) {
            scene()->removeItem(mArrows[direction]);
        }

        mArrows[direction]->deleteLater();
    }

    mArrows.clear();
}

void HsmConnectableElement::init(const QSharedPointer<model::StateMachineEntity>& modelElement) {
    HsmElement::init(modelElement);
    updateHoverRect();
    setAcceptHoverEvents(true);
}

bool HsmConnectableElement::isConnectable() const {
    return true;
}

bool HsmConnectableElement::acceptsConnections() const {
    return true;
}

const QRectF& HsmConnectableElement::hoverRect() const {
    return mHoverRect;
}

// TODO: try to implement same logic using qgraphicsitemgroup
void HsmConnectableElement::updateHoverRect() {
    qreal scaleFactor = 1.0;
    QGraphicsView* view = nullptr;

    mHoverRect = mOuterRect;

    if (scene() && scene()->views().isEmpty() == false) {
        view = scene()->views().first();

        if (view != nullptr) {
            scaleFactor = view->transform().m11();
        }

        mHoverRect = view->mapFromScene(mapRectToScene(mHoverRect)).boundingRect();
    }

    if (hasVisibleArrows()) {
        const auto arrowRect = mArrows.first()->boundingRect();
        qreal arrowLength = qMax(arrowRect.width(), arrowRect.height()) + 5.0 * scaleFactor;

        mHoverRect.adjust(-arrowLength, -arrowLength, arrowLength, arrowLength);
    }
}

void HsmConnectableElement::handleHoverEvent(const QPointF& pos) {
    if (isConnectable() == true && hasVisibleArrows() == false) {
        const QPointF sceneMousePos = mapToScene(pos);
        auto* view = scene()->views().first();
        auto viewMousePos = view->mapFromScene(sceneMousePos);
        HsmConnectableElement* childWithArrows = nullptr;

        forEachHsmChildElement(
            [&](HsmElement* child) {
                auto* connectableChild = dynamic_cast<HsmConnectableElement*>(child);
                if (connectableChild) {
                    if (connectableChild->isConnectable() && connectableChild->hasVisibleArrows()) {
                        QRectF parentChildIntersection = hoverRect().adjusted(-10, -10, 10, 10);

                        if (connectableChild->hoverRect().contains(viewMousePos) &&
                            parentChildIntersection.contains(viewMousePos) == true) {
                            childWithArrows = connectableChild;
                        } else {
                            connectableChild->removeConnectionArrows();
                        }
                    }
                }
            },
            1);  // NOTE: we only need to check direct children

        // if there is a child with connection arrows and we are within it's hover area - do nothing
        if (nullptr == childWithArrows) {
            if (hoverRect().contains(viewMousePos) == true) {
                // NOTE: For tightly compositioned elements, Qt sometimes doesnt send all hover events if user moves the mouse
                // fast enough.
                //       So we need to check all elements on the scene and remove arrows for those which are not hovered anymore
                //       (but need to account for the arrow size)
                removeConnectionArrowsForOtherElements(sceneMousePos);
                createConnectionArrows();
            }

            auto parentConnectable = dynamic_cast<HsmConnectableElement*>(hsmParentItem().get());
            if (parentConnectable) {
                parentConnectable->removeConnectionArrows();
            }
        }
    }
}

// TODO: delete every time or change visibility?
void HsmConnectableElement::createConnectionArrows() {
    if (true == mArrows.isEmpty()) {
        for (const auto direction : {ElementConnectionArrow::Direction::North,
                                     ElementConnectionArrow::Direction::East,
                                     ElementConnectionArrow::Direction::South,
                                     ElementConnectionArrow::Direction::West}) {
            ElementConnectionArrow* newArrow = new ElementConnectionArrow(nullptr, direction);
            scene()->addItem(newArrow);

            newArrow->setPos(getArrowPos(direction));
            connect(newArrow,
                    SIGNAL(connectionPositionChanged(ElementConnectionArrow*, QPointF)),
                    this,
                    SLOT(updateConnectionLine(ElementConnectionArrow*, QPointF)));
            connect(newArrow,
                    SIGNAL(connectionStarted(ElementConnectionArrow*, QPointF)),
                    this,
                    SLOT(beginConnection(ElementConnectionArrow*, QPointF)));
            connect(newArrow,
                    SIGNAL(connectionFinished(ElementConnectionArrow*, QPointF)),
                    this,
                    SLOT(finishConnectionLine(ElementConnectionArrow*, QPointF)));
            mArrows[direction] = newArrow;
        }

    } else {
        for (const auto& direction : mArrows.keys()) {
            // TODO: find then use
            // mArrows[direction]->setParentItem(nullptr);
            mArrows[direction]->setPos(getArrowPos(direction));

            if (mArrows[direction]->scene() != scene()) {
                scene()->addItem(mArrows[direction]);
            }

            mArrows[direction]->show();
            // mArrows[direction]->deleteLater();
        }
    }

    updateHoverRect();

    if (false == mEventFilterInstalled) {
        // mEventFilter = new HsmConnectableElementEventFilter(this);
        mEventFilterInstalled = true;
        scene()->installEventFilter(this);
    }
}

void HsmConnectableElement::removeConnectionArrowsForOtherElements(const QPointF& sceneMousePos) {
    const QRectF elementSceneRect = mapRectToScene(elementRect());
    QList<QPointer<HsmConnectableElement>> relatedItems;
    HsmConnectableElement* ptrElement = this;

    // Collect list of parent items
    while (nullptr != ptrElement) {
        ptrElement = dynamic_cast<HsmConnectableElement*>(ptrElement->hsmParentItem().get());

        if (ptrElement && ptrElement != this) {
            relatedItems.append(ptrElement);
        }
    }

    // Collect connectable child items
    forEachHsmChildElement([&relatedItems](HsmElement* child) {
        auto* connectableChild = dynamic_cast<HsmConnectableElement*>(child);
        if (connectableChild) {
            relatedItems.append(connectableChild);
        }
    });

    for (HsmConnectableElement* connectable : relatedItems) {
        const QRectF elementHoverRect = connectable->mapRectToScene(connectable->hoverRect());

        if (elementHoverRect.contains(elementSceneRect)) {
            connectable->removeConnectionArrows();
        } else {
            if (false == elementHoverRect.contains(sceneMousePos)) {
                connectable->removeConnectionArrows();
            }
        }
    }
}

void HsmConnectableElement::removeConnectionArrows() {
    if (hasVisibleArrows() == true) {
        for (const auto& direction : mArrows.keys()) {
            // TODO: find then use
            // mArrows[direction]->setParentItem(nullptr);
            mArrows[direction]->hide();

            if (mArrows[direction]->scene() == scene()) {
                scene()->removeItem(mArrows[direction]);
            }
            // mArrows[direction]->deleteLater();
        }

        // mArrows.clear();
        updateHoverRect();
    }
}

void HsmConnectableElement::updateConnectionArrowsPos() {
    if (hasVisibleArrows()) {
        for (const auto& direction : mArrows.keys()) {
            mArrows[direction]->setPos(getArrowPos(direction));
        }
    }

    updateHoverRect();
}

bool HsmConnectableElement::hasVisibleArrows() const {
    return (mArrows.isEmpty() == false && mArrows.first()->isVisible() == true);
}

void HsmConnectableElement::updateBoundingRect(const QRectF& newRect) {
    HsmElement::updateBoundingRect(newRect);
    qDebug() << Q_FUNC_INFO;
    updateConnectionArrowsPos();
}

bool HsmConnectableElement::onGripMoved(ElementGripItem* selectedGrip, const QPointF& pos) {
    const bool canResize = HsmElement::onGripMoved(selectedGrip, pos);

    if (true == canResize) {
        updateConnectionArrowsPos();
    }

    return canResize;
}

QPointF HsmConnectableElement::getArrowPos(ElementConnectionArrow::Direction arrowDirection) const {
    const qreal xCenter = mOuterRect.center().x();
    const qreal yCenter = mOuterRect.center().y();
    // TODO: no need to create a map with all items
    QMap<ElementConnectionArrow::Direction, QPointF> positions{
        {ElementConnectionArrow::Direction::North, QPointF(xCenter, mOuterRect.top())},
        {ElementConnectionArrow::Direction::East, QPointF(mOuterRect.right(), yCenter)},
        {ElementConnectionArrow::Direction::South, QPointF(xCenter, mOuterRect.bottom())},
        {ElementConnectionArrow::Direction::West, QPointF(mOuterRect.left(), yCenter)}};
    // qDebug() << "getArrowPos: " << xCenter << "\\" << yCenter << "   " <<  mOuterRect << "---- " <<
    // positions[arrowDirection];
    return mapToScene(positions[arrowDirection]);
    // return QPointF(xCenter, yCenter);
}

QSizeF HsmConnectableElement::getArrowSize(ElementConnectionArrow::Direction arrowDirection) const {
    QSizeF res;

    if (mArrows.empty() == false) {
        res = mArrows[arrowDirection]->boundingRect().size();
    }

    return res;
}

void HsmConnectableElement::hoverEnterEvent(QGraphicsSceneHoverEvent* event) {
    updateHoverRect();
    handleHoverEvent(event->pos());
    HsmElement::hoverEnterEvent(event);
}

void HsmConnectableElement::hoverMoveEvent(QGraphicsSceneHoverEvent* event) {
    handleHoverEvent(event->pos());
    HsmElement::hoverMoveEvent(event);
}

// TODO: redraw transitions to subitems
QVariant HsmConnectableElement::itemChange(GraphicsItemChange change, const QVariant& value) {
    if (QGraphicsItem::ItemPositionHasChanged == change) {
        removeConnectionArrows();
        // TODO: Hide grips

        // Hide arrows for child elements (if any)
        forEachHsmChildElement([](HsmElement* child) {
            if (child && child->isConnectable()) {
                qgraphicsitem_cast<HsmConnectableElement*>(child)->removeConnectionArrows();
            }
        });
    }

    return HsmElement::itemChange(change, value);
}

bool HsmConnectableElement::eventFilter(QObject* obj, QEvent* event) {
    if (event->type() == QEvent::GraphicsSceneMouseMove) {
        if (mDrawConnectionLine == false) {
            QGraphicsSceneMouseEvent* mouseEvent = static_cast<QGraphicsSceneMouseEvent*>(event);
            auto* view = scene()->views().first();

            if (mHoverRect.contains(view->mapFromScene(mouseEvent->scenePos())) == false) {
                scene()->removeEventFilter(this);
                removeConnectionArrows();
                mEventFilterInstalled = false;
            }
        }
    }

    return false;
}

void HsmConnectableElement::viewTransformChanged() {
    updateConnectionArrowsPos();
}

void HsmConnectableElement::beginConnection(ElementConnectionArrow* arrow, const QPointF& sceenePos) {
    qDebug() << Q_FUNC_INFO;
    mDrawConnectionLine = true;
    mConnection = std::make_shared<HsmTransition>();
    mConnection->init(nullptr);
    scene()->addItem(mConnection.get());
    mConnection->beginConnection(this, sceenePos);
}

// TODO: do we still need it?
void HsmConnectableElement::finishConnectionLine(ElementConnectionArrow* arrow, const QPointF& sceenePos) {
    qDebug() << Q_FUNC_INFO;
    mDrawConnectionLine = false;

    if (mConnection) {
        QPointer<HsmElement> targetElement = mConnection->connectionCandidate();

        qDebug() << "FINISH - arrow. Target" << targetElement << sceenePos;
        scene()->removeItem(mConnection.get());
        mConnection.reset();

        if (targetElement) {
            targetElement->hightlight(false);
            qDebug() << "emit elementConnected";
            emit elementConnected(this->modelId(), targetElement->modelId());
        }
    }
}

void HsmConnectableElement::updateConnectionLine(ElementConnectionArrow* arrow, const QPointF& sceenePos) {
    if (mConnection) {
        mConnection->moveConnectionTo(sceenePos);
    }
}

};  // namespace view