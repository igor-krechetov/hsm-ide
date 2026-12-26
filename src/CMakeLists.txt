find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Widgets LinguistTools)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Widgets LinguistTools)

###################################
# Debug settings
set(DEBUG_RENDERING False)
set(DEBUG_OUTPUT_FILE True)
set(DEBUG_OUTPUT_CONSOLE True)

if(DEBUG_RENDERING)
    add_definitions(-DDEBUG_RENDERING=1)
endif()

if(DEBUG_OUTPUT_FILE)
    set_source_files_properties(main.cpp PROPERTIES COMPILE_DEFINITIONS "DEBUG_OUTPUT_FILE=1")
endif()

if(DEBUG_OUTPUT_CONSOLE)
    get_source_file_property(_main_defs main.cpp COMPILE_DEFINITIONS)
    if(_main_defs)
        set_source_files_properties(main.cpp PROPERTIES COMPILE_DEFINITIONS "${_main_defs};DEBUG_OUTPUT_CONSOLE=1")
    else()
        set_source_files_properties(main.cpp PROPERTIES COMPILE_DEFINITIONS "DEBUG_OUTPUT_CONSOLE=1")
    endif()
endif()

###################################
set(TS_FILES view/ts/hsm_ide_en_001.ts)

set(RESOURCE_FILES view/res/resources.qrc)

# Create a model library target
set(MODEL_SOURCES
    model/ModelTypes.cpp
    model/ModelUtils.cpp
    model/StateMachineModel.cpp
    model/ModelElementsFactory.cpp
    model/StateMachineSerializer.cpp
    model/StateHierarchyRules.cpp
    model/ParseErrorCollector.cpp

    model/elements/EntryPoint.cpp
    model/elements/ExitPoint.cpp
    model/elements/FinalState.cpp
    model/elements/HistoryState.cpp
    model/elements/IncludeEntity.cpp
    model/elements/InitialState.cpp
    model/elements/ModelRootState.cpp
    model/elements/RegularState.cpp
    model/elements/State.cpp
    model/elements/StateMachineEntity.cpp
    model/elements/Transition.cpp

    model/elements/private/StateWithActions.cpp

    model/private/EntityIdGenerator.cpp

    model/private/serializer/HsmLayoutSerializer.cpp
    model/private/serializer/HsmMetadataSerializer.cpp
    model/private/serializer/QtCreatorMetadataSerializer.cpp

    model/actions/CallbackAction.cpp
    model/actions/NoneAction.cpp
    model/actions/TimerStartAction.cpp
    model/actions/TimerStopAction.cpp
    model/actions/TimerRestartAction.cpp
    model/actions/SendEventAction.cpp
    model/actions/ModelActionFactory.cpp
    model/actions/ModelActionUtils.cpp
)

set(VIEW_SOURCES
    view/common/ViewUtils.cpp
    view/common/DragDropUtils.cpp
    # GUI-free guard logic; built into the view library so the unit tests (which link
    # `view`) can reach it, even though it lives under controllers/private.
    controllers/private/UnsavedChangesGuard.cpp

    view/theme/ThemeManager.cpp

    view/widgets/HsmElementsList.cpp
    view/widgets/HsmGraphicsView.cpp
    view/widgets/HsmTreeView.cpp
    view/widgets/HsmPropertiesTableView.cpp
    view/widgets/WorkspaceView.cpp
    view/widgets/DropOverlayWidget.cpp
    view/widgets/QClickableSlider.cpp
    view/widgets/QImageViewArea.cpp
    view/widgets/private/HsmEntityPropertyDelegate.cpp
    view/widgets/private/HsmElementsListDelegate.cpp

    view/elements/HsmElementsFactory.cpp
    view/elements/HsmEntryPointElement.cpp
    view/elements/HsmExitPointElement.cpp
    view/elements/HsmFinalElement.cpp
    view/elements/HsmHistoryElement.cpp
    view/elements/HsmIncludeElement.cpp
    view/elements/HsmInitialElement.cpp
    view/elements/HsmStateElement.cpp
    view/elements/HsmTransition.cpp

    view/elements/private/ElementBoundaryGripItem.cpp
    view/elements/private/ElementConnectionArrow.cpp
    view/elements/private/ElementGripItem.cpp
    view/elements/private/HsmConnectableElement.cpp
    view/elements/private/HsmElement.cpp
    view/elements/private/HsmResizableElement.cpp
    view/elements/private/HsmStateTextItem.cpp
    view/elements/private/HsmStateBodySection.cpp
    view/elements/private/AutoGroupItem.cpp

    view/elements/private/styles/HsmRectangularElement.cpp
    view/elements/private/styles/HsmRoundElement.cpp

    $<$<BOOL:${DEBUG_RENDERING}>:view/elements/private/DebugRendering.cpp>

    view/models/StateMachineTreeModel.cpp
    view/models/StateMachineEntityViewModel.cpp
    view/models/FilteredFileSystemProxyModel.cpp

    controllers/IProjectController.cpp
    )

# App controllers that do not depend on the executable-only code (MainWindow, ui_*.h);
# a separate library so the unit tests can link them.
set(CONTROLLERS_SOURCES
    controllers/ModificationHistoryController.cpp
    controllers/ProjectController.cpp
    controllers/SettingsController.cpp
)

set(COMMON_SOURCES common/ObjectUtils.cpp)

set(PROJECT_SOURCES
    main.cpp

    controllers/MainEditorController.cpp
    # controllers/RecentFilesManager.cpp

    view/MainWindow.cpp
    view/AboutDialog.cpp
    view/ShortcutsDialog.cpp
    view/ParseReportDialog.cpp

    view/ui/main.ui
    view/ui/settings.ui
    view/ui/about.ui
    view/ui/shortcuts.ui
    ${TS_FILES}
)


qt_add_library(model STATIC ${MODEL_SOURCES})
qt_add_library(view STATIC ${VIEW_SOURCES})
qt_add_library(common STATIC ${COMMON_SOURCES})
qt_add_library(controllers STATIC ${CONTROLLERS_SOURCES})

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_resources(GENERATED_RESOURCE_FILES ${RESOURCE_FILES})
    list(APPEND PROJECT_SOURCES ${GENERATED_RESOURCE_FILES})
    qt_add_executable(hsm_ide
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
# Define target properties for Android with Qt 6 as:
#    set_property(TARGET hsm_ide APPEND PROPERTY QT_ANDROID_PACKAGE_SOURCE_DIR
#                 ${CMAKE_CURRENT_SOURCE_DIR}/android)
# For more information, see https://doc.qt.io/qt-6/qt-add-executable.html#target-creation

    qt_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
else()
    qt5_add_resources(GENERATED_RESOURCE_FILES ${RESOURCE_FILES})
    list(APPEND PROJECT_SOURCES ${GENERATED_RESOURCE_FILES})
    if(ANDROID)
        add_library(hsm_ide SHARED
            ${PROJECT_SOURCES}
        )
# Define properties for Android with Qt 5 after find_package() calls as:
#    set(ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    else()
        add_executable(hsm_ide
            ${PROJECT_SOURCES}
        )
    endif()

    qt5_create_translation(QM_FILES ${CMAKE_SOURCE_DIR} ${TS_FILES})
endif()

target_include_directories(model PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/model
    ${Qt${QT_VERSION_MAJOR}Core_DIR}/../../../../../.
)
target_include_directories(view PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/model
    ${Qt${QT_VERSION_MAJOR}Core_DIR}/../../../../../.
    $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/gen>
    ${CMAKE_SOURCE_DIR}/include
)
target_include_directories(common PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${Qt${QT_VERSION_MAJOR}Core_DIR}/../../../../../.
)

target_include_directories(controllers PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/model
    ${CMAKE_CURRENT_SOURCE_DIR}/model/elements
    ${CMAKE_CURRENT_SOURCE_DIR}/model/private
    ${CMAKE_CURRENT_SOURCE_DIR}/model/private/serializer
    ${CMAKE_SOURCE_DIR}/include
    ${Qt${QT_VERSION_MAJOR}Core_DIR}/../../../../../.
    $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/gen>
)

target_link_libraries(model PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Widgets)
target_link_libraries(view PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Widgets common model)
target_link_libraries(common PUBLIC Qt${QT_VERSION_MAJOR}::Core)
target_link_libraries(controllers PUBLIC Qt${QT_VERSION_MAJOR}::Core Qt${QT_VERSION_MAJOR}::Widgets model view common)

target_include_directories(hsm_ide PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
                                           ${CMAKE_CURRENT_SOURCE_DIR}/model
                                           ${CMAKE_CURRENT_SOURCE_DIR}/model/elements
                                           ${CMAKE_CURRENT_SOURCE_DIR}/model/private
                                           ${CMAKE_CURRENT_SOURCE_DIR}/model/private/serializer
                                           ${CMAKE_SOURCE_DIR}/include
                                           $<BUILD_INTERFACE:${CMAKE_BINARY_DIR}/gen>)
target_link_libraries(hsm_ide PRIVATE controllers model view common)

set_target_properties(hsm_ide PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER my.example.com
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

install(TARGETS hsm_ide
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})

install(FILES ${CMAKE_SOURCE_DIR}/packaging/hsm_ide.desktop
    DESTINATION share/applications
)

install(FILES view/res/hsm_ide.png DESTINATION share/icons/hicolor/16x16/apps)
install(FILES view/res/hsm_ide.png DESTINATION share/icons/hicolor/32x32/apps)
install(FILES view/res/hsm_ide.png DESTINATION share/icons/hicolor/64x64/apps)
install(FILES view/res/hsm_ide.png DESTINATION share/icons/hicolor/128x128/apps)
install(FILES view/res/hsm_ide.png DESTINATION share/icons/hicolor/256x256/apps)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(hsm_ide)
endif()
