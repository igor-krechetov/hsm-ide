#include "MainWindow.hpp"

#include <QAction>
#include <QClipboard>
#include <QCloseEvent>
#include <QCursor>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QScopedPointer>
#include <QSignalBlocker>
#include <QTabBar>
#include <QUrl>

#include "./ui/ui_main.h"
#include "AboutDialog.hpp"
#include "ParseReportDialog.hpp"
#include "ShortcutsDialog.hpp"
#include "controllers/MainEditorController.hpp"
#include "controllers/ProjectController.hpp"
#include "controllers/SettingsController.hpp"
#include "view/common/DragDropUtils.hpp"
#include "view/elements/private/HsmElement.hpp"
#include "view/models/StateMachineEntityViewModel.hpp"
#include "view/models/StateMachineTreeModel.hpp"
#include "view/widgets/DropOverlayWidget.hpp"
#include "view/widgets/HsmGraphicsView.hpp"
#include "view/widgets/WorkspaceView.hpp"

namespace {

QMimeData* cloneMimeData(const QMimeData* source) {
    QMimeData* clonedData = nullptr;

    if (nullptr != source) {
        const QStringList formats = source->formats();

        clonedData = new QMimeData();

        for (const auto& format : formats) {
            clonedData->setData(format, source->data(format));
        }
    }

    return clonedData;
}

}  // namespace

MainWindow::MainWindow(MainEditorController* parent)
    : QMainWindow(nullptr)
    , ui(new Ui_hsm_ide)
    , mController(parent) {
    ui->setupUi(this);
    connect(ui->actionShowGrid, &QAction::toggled, this, &MainWindow::handleToggleGrid);
    connect(ui->actionSnapToGrid, &QAction::toggled, this, &MainWindow::handleToggleSnapToGrid);
    // Note: actionQuit's triggered() -> close() is wired in main.ui, so File -> Exit also
    // goes through closeEvent and the unsaved-changes guard. No extra connect needed here.

    // Conect events for HsmTreeView
    connect(ui->modelTree, &HsmTreeView::elementDoubleClickEvent, this, &MainWindow::onHsmElementDoubleClickEvent);

    // Connect sidebar actions to generic slot using toggled(bool)
    QList<QAction*> sidebarActions = ui->leftSideBar->actions();
    for (QAction* action : sidebarActions) {
        connect(action, &QAction::toggled, this, &MainWindow::onSidebarActionTriggered);
        ui->menuActiveSidePanel->addAction(action);
    }

    // Delete dummy tab
    ui->projectTabs->removeTab(0);

    // Enable drop-to-open across the whole central area; drops are handled in eventFilter()
    installCentralAreaDropFilter();

    mSettingsController = std::make_unique<SettingsController>();
    updateRecentHsmMenu();
    updateRecentWorkspacesMenu();

    connect(mController,
            &MainEditorController::projectImportFinished,
            this,
            [this](const QString& path, const model::ParseErrorCollector& report) {
                ParseReportDialog::showReport(this, QFileInfo(path).fileName(), report);
            });

    connect(mController, &MainEditorController::hsmProjectOpened, this, [this](const QString& path) {
        if (mSettingsController) {
            mSettingsController->addRecentHsm(path);
            updateRecentHsmMenu();
        }
    });

    connect(ui->btnShowEmptyFolders, &QToolButton::toggled, ui->workspaceTree, &WorkspaceView::setShowEmptyFolders);
    connect(ui->btnCreateWorkspaceFile,
            &QToolButton::clicked,
            ui->workspaceTree,
            &WorkspaceView::createWorkspaceFileInSelection);
    connect(ui->btnCreateWorkspaceFolder,
            &QToolButton::clicked,
            ui->workspaceTree,
            &WorkspaceView::createWorkspaceFolderInSelection);
    connect(ui->btnCollapseWorkspace, &QToolButton::clicked, ui->workspaceTree, &WorkspaceView::collapseWorkspaceTree);
    connect(ui->workspaceTree, &WorkspaceView::workspaceFileActivated, this, [this](const QString& path) {
        if (path.isEmpty() == false) {
            mController->openProject(path);
        }
    });
    connect(
        ui->workspaceTree,
        &WorkspaceView::workspacePathRenamed,
        this,
        [this](const QString& oldPath, const QString& newPath) { mController->handleWorkspacePathRenamed(oldPath, newPath); });

    // Select default side menu
    ui->actionShowTabHsmElements->setChecked(true);
    ui->actionShowGrid->setChecked(true);
    ui->actionSnapToGrid->setChecked(false);
    ui->actionUndo->setEnabled(false);
    ui->actionRedo->setEnabled(false);
}

MainWindow::~MainWindow() {
    delete ui;
}

QPointer<HsmGraphicsView> MainWindow::currentView() {
    if ((nullptr != ui->projectTabs) && (ui->projectTabs->count() > 0)) {
        return qobject_cast<HsmGraphicsView*>(ui->projectTabs->currentWidget());
    }

    return nullptr;
}

QPointer<HsmGraphicsView> MainWindow::getViewByIndex(const int index) {
    QPointer<HsmGraphicsView> res;

    if (nullptr != ui->projectTabs) {
        res = qobject_cast<HsmGraphicsView*>(ui->projectTabs->widget(index));
    }

    return res;
}

void MainWindow::handleOpenWorkspace() {
    QString rootDir = QFileDialog::getExistingDirectory(this, tr("Select Directory"));

    if (rootDir.isEmpty() == false) {
        openWorkspace(rootDir);
    }
}

void MainWindow::handleCloseWorkspace() {
    Q_ASSERT(ui->workspaceTree != nullptr);

    ui->workspaceTree->clearWorkspace();
}

void MainWindow::handleNewFile() {
    mController->createProject();
}

void MainWindow::handleOpenFile() {
    const QString initialDir = ((nullptr == mActiveProject || mActiveProject->modelPath().isEmpty())
                                    ? QString("~")
                                    : QFileInfo(mActiveProject->modelPath()).absolutePath());
    QString fileName =
        QFileDialog::getOpenFileName(this, tr("Open SCXML File"), initialDir, tr("SCXML Files (*.scxml);;All Files (*)"));

    if (fileName.isEmpty() == false) {
        mController->openProject(fileName);
    }
}

void MainWindow::handleSave() {
    saveProject(mActiveProject);
}

void MainWindow::handleSaveAs() {
    saveProjectAs(mActiveProject);
}

bool MainWindow::saveProject(const ProjectControllerPtr& project) {
    bool saved = false;

    if (project) {
        if (project->modelPath().isEmpty()) {
            saved = saveProjectAs(project);
        } else {
            saved = project->exportModel();
        }
    }

    return saved;
}

bool MainWindow::saveProjectAs(const ProjectControllerPtr& project) {
    bool saved = false;

    if (project) {
        const QString initialDir =
            (project->modelPath().isEmpty() ? QString("~") : QFileInfo(project->modelPath()).absolutePath());
        QString fileName = QFileDialog::getSaveFileName(this,
                                                        tr("Save SCXML File As"),
                                                        initialDir,
                                                        tr("SCXML Files (*.scxml);;All Files (*)"));

        if (!fileName.isEmpty()) {
            if (!fileName.endsWith(".scxml", Qt::CaseInsensitive)) {
                fileName += ".scxml";
            }

            if (project->exportModel(fileName)) {
                if (mSettingsController) {
                    mSettingsController->addRecentHsm(fileName);
                    updateRecentHsmMenu();
                }

                saved = true;
            }
        }
    }

    return saved;
}

void MainWindow::handleUndo() {
    if (mActiveProject) {
        mActiveProject->undo();
        ui->actionUndo->setEnabled(mActiveProject->canUndo());
        ui->actionRedo->setEnabled(mActiveProject->canRedo());
    }
}

void MainWindow::handleRedo() {
    if (mActiveProject) {
        mActiveProject->redo();
        ui->actionUndo->setEnabled(mActiveProject->canUndo());
        ui->actionRedo->setEnabled(mActiveProject->canRedo());
    }
}

void MainWindow::handleCloseCurrentProject() {
    if (mActiveProject) {
        if (confirmDiscardUnsaved({mActiveProject}, true)) {
            mController->closeProject(mActiveProject);
        }
    }
}

void MainWindow::handleCloseAllProjects() {
    if (confirmDiscardUnsaved(mController->openedProjects(), false)) {
        // block signals from projectTabs to avoid processing tab selection events
        QSignalBlocker block(ui->projectTabs);

        mActiveProject.clear();
        mController->closeAllProjects();
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (confirmDiscardUnsaved(mController->openedProjects(), false)) {
        event->accept();
    } else {
        event->ignore();
    }
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    bool handled = false;
    const QEvent::Type eventType = event->type();
    const bool isDragDropEvent = (QEvent::DragEnter == eventType) || (QEvent::DragMove == eventType) ||
                                 (QEvent::DragLeave == eventType) || (QEvent::Drop == eventType);

    if (isDragDropEvent && isCentralAreaDropTarget(watched)) {
        handled = handleCentralAreaDragDrop(event);
    } else if ((QEvent::Resize == eventType) && (watched == ui->centralwidget) && (nullptr != mDropOverlay) &&
               mDropOverlay->isVisible()) {
        mDropOverlay->setGeometry(ui->centralwidget->rect());
    }

    return handled ? true : QMainWindow::eventFilter(watched, event);
}

void MainWindow::installCentralAreaDropFilter() {
    ui->centralwidget->setAcceptDrops(true);
    ui->centralwidget->installEventFilter(this);

    ui->projectTabs->setAcceptDrops(true);
    ui->projectTabs->installEventFilter(this);

    ui->projectTabs->tabBar()->setAcceptDrops(true);
    ui->projectTabs->tabBar()->installEventFilter(this);
}

bool MainWindow::isCentralAreaDropTarget(QObject* watched) const {
    bool isTarget = (watched == ui->centralwidget) || (watched == ui->projectTabs) || (watched == ui->projectTabs->tabBar());

    if (false == isTarget) {
        const int tabCount = ui->projectTabs->count();

        for (int index = 0; index < tabCount; ++index) {
            HsmGraphicsView* view = qobject_cast<HsmGraphicsView*>(ui->projectTabs->widget(index));

            if ((nullptr != view) && (watched == view->viewport())) {
                isTarget = true;
                break;
            }
        }
    }

    return isTarget;
}

bool MainWindow::handleCentralAreaDragDrop(QEvent* event) {
    bool handled = false;

    switch (event->type()) {
        case QEvent::DragEnter:
        case QEvent::DragMove: {
            QDragMoveEvent* dragMoveEvent = static_cast<QDragMoveEvent*>(event);

            if (dragMoveEvent->mimeData()->hasUrls()) {
                const bool openable =
                    view::DragDropUtils::hasScxml(view::DragDropUtils::localPathsFromUrls(dragMoveEvent->mimeData()->urls()));

                if (openable) {
                    showDropOverlay();
                    dragMoveEvent->acceptProposedAction();
                } else {
                    hideDropOverlay();
                    dragMoveEvent->ignore();
                }

                handled = true;
            }
            // non-uri-list (hsm/element): leave handled=false so the view handles it
            break;
        }
        case QEvent::DragLeave: {
            hideDropOverlay();
            // do not consume: lets watched widgets reset their own state
            break;
        }
        case QEvent::Drop: {
            QDropEvent* dropEvent = static_cast<QDropEvent*>(event);

            if (dropEvent->mimeData()->hasUrls()) {
                hideDropOverlay();
                const QStringList scxmlPaths = view::DragDropUtils::filterScxmlPaths(
                    view::DragDropUtils::localPathsFromUrls(dropEvent->mimeData()->urls()));

                for (const QString& path : scxmlPaths) {
                    if (path.isEmpty() == false) {
                        mController->openProject(path);
                    }
                }

                dropEvent->acceptProposedAction();
                handled = true;
            }
            break;
        }
        default:
            break;
    }

    return handled;
}

void MainWindow::showDropOverlay() {
    if (nullptr == mDropOverlay) {
        mDropOverlay = new view::DropOverlayWidget(ui->centralwidget);
    }

    mDropOverlay->setGeometry(ui->centralwidget->rect());
    mDropOverlay->raise();
    mDropOverlay->show();
}

void MainWindow::hideDropOverlay() {
    if (nullptr != mDropOverlay) {
        mDropOverlay->hide();
    }
}

bool MainWindow::confirmDiscardUnsaved(const QList<ProjectControllerPtr>& projects, const bool singleProjectContext) {
    return mController->confirmDiscardUnsaved(
        projects,
        singleProjectContext,
        [this](const QStringList& affectedProjectNames, bool single) {
            return promptForUnsavedChanges(affectedProjectNames, single);
        },
        [this](const ProjectControllerPtr& project) { return saveProject(project); });
}

UnsavedChangesChoice MainWindow::promptForUnsavedChanges(const QStringList& affectedProjectNames,
                                                         const bool singleProjectContext) {
    const QString saveLabel = singleProjectContext ? tr("Save") : tr("Save All");

    QMessageBox dialog(this);
    dialog.setIcon(QMessageBox::Warning);
    dialog.setWindowTitle(tr("Unsaved Changes"));
    dialog.setText(tr("The following project(s) have unsaved changes:\n\n%1").arg(affectedProjectNames.join("\n")));
    dialog.setInformativeText(tr("Do you want to save your changes before closing?"));

    QPushButton* saveButton = dialog.addButton(saveLabel, QMessageBox::AcceptRole);
    QPushButton* discardButton = dialog.addButton(tr("Discard"), QMessageBox::DestructiveRole);
    QPushButton* cancelButton = dialog.addButton(tr("Cancel"), QMessageBox::RejectRole);
    dialog.setDefaultButton(saveButton);

    dialog.exec();

    UnsavedChangesChoice choice = UnsavedChangesChoice::Cancel;

    if (dialog.clickedButton() == saveButton) {
        choice = UnsavedChangesChoice::SaveAll;
    } else if (dialog.clickedButton() == discardButton) {
        choice = UnsavedChangesChoice::Discard;
    } else if (dialog.clickedButton() == cancelButton) {
        choice = UnsavedChangesChoice::Cancel;
    }

    return choice;
}

// =================================================================================================================
// Edit menu items

void MainWindow::handleClipboardCopy() {
    copySelectedItems();
}

void MainWindow::handleClipboardCut() {
    if (copySelectedItems() == true) {
        deleteSelectedItems();
    }
}

void MainWindow::handleClipboardPaste() {
    if (mActiveProject) {
        const QString clipboardText = QGuiApplication::clipboard()->text();
        QPointer<HsmGraphicsView> viewPtr = currentView();

        if ((clipboardText.isEmpty() == false) && (nullptr != viewPtr)) {
            const QPoint cursorPosInView = viewPtr->viewport()->mapFromGlobal(QCursor::pos());
            const QPointF cursorScenePos = viewPtr->mapToScene(cursorPosInView);
            mActiveProject->pasteScxmlElements(clipboardText, viewPtr->getSelectedElements(), cursorScenePos, true);
        }
    }
}

void MainWindow::handleSelectAll() {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->selectAllHsmElements();
    }
}

void MainWindow::handleEditSelected() {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->setFocus();
        viewPtr->beginSelectedElementEditing();
    }
}

void MainWindow::handleDuplicateSelected() {
    QPointer<HsmGraphicsView> viewPtr = currentView();
    QClipboard* clipboard = QGuiApplication::clipboard();
    std::unique_ptr<QMimeData> originalClipboardData(cloneMimeData(clipboard->mimeData()));

    if (nullptr != viewPtr) {
        const QList<model::EntityID_t> selectedIds = viewPtr->getSelectedElements();
        QPointer<view::HsmElement> ptrParent;

        // we want to duplicate elements on the same level as selected item
        // find if any of the selected elements has a parent and select the first one (in case of multiple elements)
        for (const auto& id : selectedIds) {
            QPointer<view::HsmElement> element = viewPtr->findHsmElement(id);

            if (element) {
                ptrParent = element->hsmParentItem();

                if (nullptr != ptrParent) {
                    break;
                }
            }
        }

        if (copySelectedItems() == true) {
            viewPtr->clearSelection();

            if (nullptr != ptrParent) {
                viewPtr->selectHsmElement(ptrParent->modelId());
            }

            handleClipboardPaste();
        }
    }

    if (originalClipboardData) {
        clipboard->setMimeData(originalClipboardData.release());
    }
}

// =================================================================================================================
// View menu items

void MainWindow::handleZoomIn() {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->zoomIn();
    }
}

void MainWindow::handleZoomOut() {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->zoomOut();
    }
}

void MainWindow::handleResetZoom() {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->resetZoom();
    }
}

void MainWindow::handleFitToView() {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->fitSceneToView();
    }
}

void MainWindow::handleToggleGrid(const bool enabled) {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->setGridVisible(enabled);
    }
}

void MainWindow::handleToggleSnapToGrid(const bool enabled) {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if (nullptr != viewPtr) {
        viewPtr->setSnapToGridEnabled(enabled);
    }
}

// =================================================================================================================
void MainWindow::handleAbout() {
    AboutDialog aboutDlg(this);

    aboutDlg.exec();
}

void MainWindow::handleKeyboardShortcuts() {
    ShortcutsDialog shortcutsDlg(this);

    shortcutsDlg.exec();
}

void MainWindow::projectTabSelected(int index) {
    if (nullptr != mController) {
        QPointer<HsmGraphicsView> view = getViewByIndex(index);

        if (nullptr != view) {
            mController->switchToProject(view->projectController<ProjectController>());
        }
    }
}

void MainWindow::projectTabCloseRequested(int index) {
    if (nullptr != mController) {
        QPointer<HsmGraphicsView> view = getViewByIndex(index);

        if (nullptr != view) {
            ProjectControllerPtr project = view->projectController<ProjectController>();

            if (project && confirmDiscardUnsaved({project}, true)) {
                mController->closeProject(project);
            }
        }
    }
}

void MainWindow::deleteSelectedItems() {
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if ((nullptr != viewPtr) && (nullptr != viewPtr->scene())) {
        viewPtr->deleteSelectedItems();
    }
}

bool MainWindow::copySelectedItems() {
    bool res = false;
    QPointer<HsmGraphicsView> viewPtr = currentView();

    if ((nullptr != viewPtr) && (nullptr != viewPtr->scene()) && mActiveProject) {
        const QList<model::EntityID_t> selectedIds = viewPtr->getSelectedElements();
        const QString scxmlData = mActiveProject->serializeElementsToScxml(selectedIds);

        if (scxmlData.isEmpty() == false) {
            QGuiApplication::clipboard()->setText(scxmlData);
            res = true;
        }
    }

    return res;
}

// void MainWindow::cutSelectedItems() {
//     QPointer<HsmGraphicsView> viewPtr = currentView();

//     if ((nullptr != viewPtr) && (nullptr != viewPtr->scene()) && mActiveProject) {
//         const QList<model::EntityID_t> selectedIds = viewPtr->getSelectedElements();
//         const QString scxmlData = mActiveProject->serializeElementsToScxml(selectedIds);

//         if (scxmlData.isEmpty() == false) {
//             QGuiApplication::clipboard()->setText(scxmlData);
//             deleteSelectedItems();
//         }
//     }
// }

// void MainWindow::pasteClipboardItems() {
//     if (mActiveProject) {
//         const QString clipboardText = QGuiApplication::clipboard()->text();

//         if (clipboardText.isEmpty() == false) {
//             mActiveProject->pasteScxmlElements(clipboardText, currentView()->getSelectedElements());
//         }
//     }
// }

void MainWindow::onGraphicsViewSelectionChanged() {
    // Get selected elements from graphics view
    auto selectedIds = currentView()->getSelectedElements();

    // nothing or several elements selected: reset, so the previous element is not shown (and edited) anymore
    selectModelEntityById((selectedIds.size() == 1) ? selectedIds.first() : model::INVALID_MODEL_ID);
}

void MainWindow::onModelTreeSelectionChanged(const QModelIndex& current, const QModelIndex& /*previous*/) {
    selectModelEntityById(current.data(Qt::UserRole).toUInt());
}

void MainWindow::openWorkspace(const QString& rootDir) {
    Q_ASSERT(ui->workspaceTree != nullptr);
    const QFileInfo info(rootDir);

    if (info.exists() && info.isDir()) {
        ui->workspaceTree->setWorkspaceRoot(rootDir);
        ui->workspaceTree->setShowEmptyFolders(ui->btnShowEmptyFolders->isChecked());

        if (mSettingsController) {
            mSettingsController->addRecentWorkspace(rootDir);
            updateRecentWorkspacesMenu();
        }
    } else {
        qDebug() << "openWorkspace: not a directory, ignoring:" << rootDir;
    }
}

void MainWindow::updateMenuItemsRecent(QMenu* menu,
                                       const QStringList& items,
                                       const std::function<void(const QString&)>& callbackOpen,
                                       const std::function<void()>& callbackClear) {
    Q_ASSERT(menu != nullptr);

    menu->clear();

    if (items.isEmpty()) {
        menu->setEnabled(false);
        return;
    }

    menu->setEnabled(true);

    for (const QString& curPath : items) {
        QAction* entryAction = menu->addAction(curPath);
        connect(entryAction, &QAction::triggered, this, [callbackOpen, curPath]() { callbackOpen(curPath); });
    }

    menu->addSeparator();
    QAction* clearAction = menu->addAction(tr("Clear Menu"));
    connect(clearAction, &QAction::triggered, this, callbackClear);
}

void MainWindow::updateRecentHsmMenu() {
    Q_ASSERT(mSettingsController != nullptr);

    updateMenuItemsRecent(
        ui->menuRecentFiles,
        mSettingsController->recentHsm(),
        [this](const QString& path) {
            const QFileInfo hsmInfo(path);

            if (!hsmInfo.exists() || !hsmInfo.isFile()) {
                mSettingsController->removeRecentHsm(path);
                updateRecentHsmMenu();
                QMessageBox::warning(this,
                                     tr("Recent File Not Found"),
                                     tr("Cannot open recent HSM because the file no longer exists:\n%1").arg(path));
                return;
            }

            mController->openProject(path);
        },
        [this]() {
            mSettingsController->clearRecentHsm();
            updateRecentHsmMenu();
        });
}

void MainWindow::updateRecentWorkspacesMenu() {
    Q_ASSERT(mSettingsController != nullptr);

    updateMenuItemsRecent(
        ui->menuRecentWorkspaces,
        mSettingsController->recentWorkspaces(),
        [this](const QString& path) {
            const QFileInfo workspaceInfo(path);

            if (!workspaceInfo.exists() || !workspaceInfo.isDir()) {
                mSettingsController->removeRecentWorkspace(path);
                updateRecentWorkspacesMenu();
                QMessageBox::warning(this,
                                     tr("Recent Workspace Not Found"),
                                     tr("Cannot open recent workspace because the directory no longer exists:\n%1").arg(path));
                return;
            }

            openWorkspace(path);
        },
        [this]() {
            mSettingsController->clearRecentWorkspaces();
            updateRecentWorkspacesMenu();
        });
}

void MainWindow::onHsmElementDoubleClickEvent(QWeakPointer<model::StateMachineEntity> entity) {
    Q_ASSERT(mController != nullptr);
    mController->handleHsmElementDoubleClick(entity);
}

// =================================================================================================================
void MainWindow::projectOpened(ProjectControllerPtr project) {
    qDebug() << Q_FUNC_INFO;
    HsmGraphicsView* newView = new HsmGraphicsView();
    QGraphicsScene* scene = new QGraphicsScene();

    connect(scene, &QGraphicsScene::selectionChanged, this, &MainWindow::onGraphicsViewSelectionChanged);
    connect(newView, &HsmGraphicsView::hsmElementDoubleClickEvent, this, &MainWindow::onHsmElementDoubleClickEvent);
#ifdef DEBUG_RENDERING
    connect(newView, &HsmGraphicsView::mouseMoved, this, &MainWindow::onViewMouseMoved);
#endif

    newView->setScene(scene);

    // Add the new view's viewport to the central-area drop filter so central-area drops
    // work over the editor (the view already enables drops in its constructor).
    newView->viewport()->installEventFilter(this);
    newView->viewport()->setAcceptDrops(true);
    newView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    newView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    newView->setGridVisible(ui->actionShowGrid->isChecked());
    newView->setSnapToGridEnabled(ui->actionSnapToGrid->isChecked());

    project->registerView(newView);
    ui->projectTabs->addTab(newView, project->name());

    connect(project.data(), &ProjectController::projectModelChanged, this, [this](QPointer<ProjectController> projectRaw) {
        if (projectRaw) {
            const int projectIndex = ui->projectTabs->indexOf(projectRaw->view());
            if (projectIndex != -1) {
                ui->projectTabs->setTabText(projectIndex,
                                            (projectRaw->isModified() ? "*" + projectRaw->name() : projectRaw->name()));
                if (mActiveProject && mActiveProject.data() == projectRaw.data()) {
                    ui->actionUndo->setEnabled(projectRaw->canUndo());
                    ui->actionRedo->setEnabled(projectRaw->canRedo());
                }
            } else {
                qCritical() << "MainWindow::projectOpened: project view not found in tabs";
            }
        }
    });
}

void MainWindow::projectSelected(ProjectControllerPtr project) {
    qDebug() << Q_FUNC_INFO << __LINE__ << project;
    mActiveProject = project;

    if (!mActiveProject.isNull()) {
        const int projectIndex = ui->projectTabs->indexOf(mActiveProject->view());

        if (projectIndex != -1) {
            ui->projectTabs->setCurrentIndex(projectIndex);
            mActiveProject->view()->setGridVisible(ui->actionShowGrid->isChecked());
            mActiveProject->view()->setSnapToGridEnabled(ui->actionSnapToGrid->isChecked());
            ui->modelTree->setModel(mActiveProject->hsmStructureModel());
            ui->entityProperties->setModel(mActiveProject->hsmEntityViewModel());
            ui->entityProperties->setColumnWidth(0, 140);
            ui->actionUndo->setEnabled(mActiveProject->canUndo());
            ui->actionRedo->setEnabled(mActiveProject->canRedo());
            connect(ui->modelTree->selectionModel(),
                    &QItemSelectionModel::currentChanged,
                    this,
                    &MainWindow::onModelTreeSelectionChanged);
        } else {
            qCritical() << "MainWindow::projectSelected: project view not found in tabs";
        }
    } else {
        qCritical() << "MainWindow::projectSelected: project is nullptr";
        ui->actionUndo->setEnabled(false);
        ui->actionRedo->setEnabled(false);
    }
}

void MainWindow::projectClosed(ProjectControllerPtr project) {
    if (project) {
        const int projectIndex = ui->projectTabs->indexOf(project->view());

        if (projectIndex != -1) {
            ui->projectTabs->removeTab(projectIndex);
            project->view()->deleteLater();
        }

        if (project == mActiveProject) {
            ui->modelTree->setModel(nullptr);
            ui->entityProperties->setModel(nullptr);
            mActiveProject.clear();
            ui->actionUndo->setEnabled(false);
            ui->actionRedo->setEnabled(false);
        }
    }
}

// =================================================================================================================
#ifdef DEBUG_RENDERING
void MainWindow::onViewMouseMoved(const QPointF& scenePos) {
    // display position in the statusbar for scene and view
    auto viewPos = currentView()->mapFromScene(scenePos);

    ui->statusbar->showMessage(
        QString("Scene: %1, %2 | View: %3, %4").arg(scenePos.x()).arg(scenePos.y()).arg(viewPos.x()).arg(viewPos.y()));
}
#endif  // DEBUG_RENDERING

// =================================================================================================================
void MainWindow::selectModelEntityById(model::EntityID_t id) {
    qDebug() << Q_FUNC_INFO << "Selecting entity id=" << id;
    // Select in entityProperties
    auto* entityModel = qobject_cast<view::StateMachineEntityViewModel*>(ui->entityProperties->model());

    if (entityModel) {
        entityModel->selectEntityById(id);
    }

    if (model::INVALID_MODEL_ID == id) {
        // Reset only the views that follow the selection. The canvas keeps its own (empty or multi) selection.
        QSignalBlocker blockerTree(ui->modelTree);
        ui->modelTree->setCurrentIndex(QModelIndex());
    } else {
        // Select in graphics view
        QSignalBlocker blockerView(currentView()->scene());  // block signals from graphics scene

        currentView()->selectHsmElement(id);

        // Select in modelTree
        auto* treeModel = qobject_cast<view::StateMachineTreeModel*>(ui->modelTree->model());
        if (treeModel) {
            QSignalBlocker blockerTree(ui->modelTree);  // block signals from tree view
            QModelIndex idx = treeModel->findModelEntity(id);

            if (idx.isValid()) {
                ui->modelTree->setCurrentIndex(idx);
            }
        }
    }
}

// TODO: would be good to move to custom widget
void MainWindow::onSidebarActionTriggered(bool checked) {
    QAction* senderAction = qobject_cast<QAction*>(sender());

    if (nullptr != senderAction) {
        QList<QAction*> sidebarActions = ui->leftSideBar->actions();

        if (false == checked) {
            // If toggled off, hide dockSidebarTabs and uncheck all
            ui->dockSidebarTabs->hide();

            for (QAction* action : sidebarActions) {
                action->setChecked(false);
            }
        } else {
            // Otherwise, show dockSidebarTabs, set the correct page and uncheck other actions
            for (QAction* action : sidebarActions) {
                // block signals so that we don't tigger onSidebarActionTriggered
                QSignalBlocker block(action);

                action->setChecked(action == senderAction);
            }
            ui->dockSidebarTabs->show();

            // to store previous size set by user for each page
            static QMap<int, int> sLastPageSize = {{1, 260}, {2, 260}};
            QWidget* selectedPage = nullptr;

            if (senderAction == ui->actionShowTabHsmElements) {
                selectedPage = ui->pageElements;
            } else if (senderAction == ui->actionShowTabWorkspace) {
                selectedPage = ui->pageWorkspace;
            } else if (senderAction == ui->actionShowTabDebug) {
                selectedPage = ui->pageDebug;
            }

            if (nullptr != selectedPage) {
                // store size of previous page
                // qDebug() << "--- store last size" << ui->stackedWidget->currentIndex() << ui->dockSidebarTabs->width();
                sLastPageSize.insert(ui->stackedWidget->currentIndex(), ui->dockSidebarTabs->width());

                // change page
                ui->stackedWidget->setCurrentWidget(selectedPage);

                if (senderAction == ui->actionShowTabHsmElements) {
                    // Elements page should have a fixed, non-resizable size
                    ui->dockSidebarTabs->setMaximumWidth(ui->pageElements->minimumWidth());
                } else {
                    // restore size for the new page
                    const int lastSize = sLastPageSize.value(ui->stackedWidget->currentIndex(), 0);

                    // qDebug() << "--- lastSize" << ui->stackedWidget->currentIndex() << lastSize;

                    ui->dockSidebarTabs->setMinimumWidth(0);
                    ui->dockSidebarTabs->setMaximumWidth(1024);

                    if (lastSize > 0) {
                        QList<QDockWidget*> docks = {ui->dockSidebarTabs};
                        QList<int> sizes = {lastSize};

                        resizeDocks(docks, sizes, Qt::Horizontal);
                    }
                }
            }
        }
    }
}
