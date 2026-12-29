find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Test)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Test)

set(TEST_OBJECTS
    model/ModelTypesTest.cpp
    model/EntityIdGeneratorTest.cpp
    model/EntityIdGeneratorPropertyTest.cpp
    model/ModelIntegrationPropertyTest.cpp
    model/StateMachineEntityTest.cpp
    
    model/ModelActionsTest.cpp
    model/ModelUtilsIncludePathTest.cpp
    model/ModelElementsFactoryTest.cpp
    model/StateMachineModelTest.cpp
    model/ParseErrorCollectorTest.cpp
    model/StateHierarchyRulesTest.cpp
    model/StateMachineSerializer/StateMachineSerializerSerializationTest.cpp
    model/StateMachineSerializer/StateMachineSerializerDeserializationTest.cpp
    model/StateMachineSerializer/AllElementsScxml2genJointTest.cpp
    model/StateMachineSerializer/SerializerPropertyTest.cpp
    model/StateMachineSerializer/FormatDetectionTest.cpp
    model/StateMachineSerializer/HsmUidSerializationTest.cpp
    model/StateMachineSerializer/HsmLayoutSerializerTest.cpp
    model/StateMachineSerializer/FormatRoundTripIntegrationTest.cpp
    model/StateMachineSerializer/QtGeometryDeserializationTest.cpp
    model/StateMachineSerializer/QtGeometryPreservationTest.cpp
    model/StateMachineSerializer/PasteUnwrappedScxmlTest.cpp

    model/elements/RegularStateTest.cpp
    model/elements/HistoryStateTest.cpp
    model/elements/InitialStateTest.cpp
    model/elements/FinalStateTest.cpp
    model/elements/EntryPointTest.cpp
    model/elements/ExitPointTest.cpp
    model/elements/TransitionTest.cpp
    model/elements/IncludeEntityTest.cpp
    model/elements/ModelRootStateTest.cpp
    model/elements/MultipleActionsTest.cpp

    view/HsmGraphicsViewTest.cpp
    view/StateMachineEntityViewModelTest.cpp
    view/HsmGraphicsViewPropertyTest.cpp
    view/HsmGraphicsViewOverlapWarningTest.cpp
    view/HsmTransitionDuplicateRenderingPropertyTest.cpp
    view/HsmElementDragTest.cpp
    view/AutoGroupItemCursorTest.cpp
    view/HsmTransitionGripVisibilityTest.cpp
    view/HsmTransitionAnchorPreservationTest.cpp
    view/HsmTransitionRegripOnResizePropertyTest.cpp
    view/HsmTransitionAnchorTest.cpp
    view/HsmTransitionPerpendicularEndpointTest.cpp
    view/HsmTransitionValidityTest.cpp
    view/HsmTransitionBoundingRectTest.cpp
    view/ElementGridAlignmentPropertyTest.cpp
    view/ElementGridAlignmentIntegrationTest.cpp
    view/HsmElementDefaultSizeTest.cpp
    view/HsmResizableElementChildOnEdgeTest.cpp
    view/HsmStateElementSelfTransitionTeardownTest.cpp
    view/UnsavedChangesGuardTest.cpp
    view/WorkspaceViewCollisionPropertyTest.cpp
    view/WorkspaceViewDropPropertyTest.cpp
    view/WorkspaceViewCopyDecisionTest.cpp
    view/DragDropUtilsPropertyTest.cpp

    controllers/MainEditorControllerOpenProjectPropertyTest.cpp
    controllers/ProjectImportReportPropertyTest.cpp
    controllers/ModificationHistoryControllerTest.cpp
    controllers/ProjectControllerTest.cpp
    controllers/SettingsControllerTest.cpp
)

foreach(testObject ${TEST_OBJECTS})
    get_filename_component(testName ${testObject} NAME_WE)

    if(COMMAND qt_add_test)
        qt_add_test(${testName}
            SOURCES
                TestMain.cpp
                ${testObject}
        )
    else()
        add_executable(${testName}
            TestMain.cpp
            ${testObject}
        )
        add_test(NAME ${testName} COMMAND ${testName})
    endif()

    target_include_directories(${testName} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/src/model
        ${CMAKE_SOURCE_DIR}/src/model/elements
        ${CMAKE_SOURCE_DIR}/src/model/private
        ${CMAKE_SOURCE_DIR}/src/model/private/serializer
        ${CMAKE_SOURCE_DIR}/src/view
    )

    target_link_libraries(${testName} PRIVATE
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Test
        controllers
        model
        view
    )

    target_compile_definitions(${testName} PRIVATE
        HSM_IDE_TEST_SCXML_ROOT_DEFAULT="${CMAKE_SOURCE_DIR}/tests/data/scxml"
        HSM_IDE_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
        HSM_IDE_SCXML2GEN_SCRIPT="${CMAKE_SOURCE_DIR}/thirdparty/hsmcpp/tools/scxml2gen/scxml2gen.py"
    )
endforeach()
