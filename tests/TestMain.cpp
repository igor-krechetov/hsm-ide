#include <QByteArray>
#include <QtGlobal>

using TestRunner = int (*)(int, char**);

int runModelTypesTest(int argc, char** argv) __attribute__((weak));
int runEntityIdGeneratorTest(int argc, char** argv) __attribute__((weak));
int runEntityIdGeneratorPropertyTest(int argc, char** argv) __attribute__((weak));
int runModelIntegrationPropertyTest(int argc, char** argv) __attribute__((weak));
int runStateMachineEntityTest(int argc, char** argv) __attribute__((weak));
int runRegularStateTest(int argc, char** argv) __attribute__((weak));
int runHistoryStateTest(int argc, char** argv) __attribute__((weak));
int runInitialStateTest(int argc, char** argv) __attribute__((weak));
int runFinalStateTest(int argc, char** argv) __attribute__((weak));
int runEntryPointTest(int argc, char** argv) __attribute__((weak));
int runExitPointTest(int argc, char** argv) __attribute__((weak));
int runTransitionTest(int argc, char** argv) __attribute__((weak));
int runModelActionsTest(int argc, char** argv) __attribute__((weak));
int runModelUtilsIncludePathTest(int argc, char** argv) __attribute__((weak));
int runMultipleActionsTest(int argc, char** argv) __attribute__((weak));
int runIncludeEntityTest(int argc, char** argv) __attribute__((weak));
int runModelRootStateTest(int argc, char** argv) __attribute__((weak));
int runModelElementsFactoryTest(int argc, char** argv) __attribute__((weak));
int runStateMachineModelTest(int argc, char** argv) __attribute__((weak));
int runParseErrorCollectorTest(int argc, char** argv) __attribute__((weak));
int runStateHierarchyRulesTest(int argc, char** argv) __attribute__((weak));
int runStateMachineSerializerSerializationTest(int argc, char** argv) __attribute__((weak));
int runStateMachineSerializerDeserializationTest(int argc, char** argv) __attribute__((weak));
int runAllElementsScxml2genJointTest(int argc, char** argv) __attribute__((weak));
int runFormatDetectionTest(int argc, char** argv) __attribute__((weak));
int runHsmGraphicsViewTest(int argc, char** argv) __attribute__((weak));
int runStateMachineEntityViewModelTest(int argc, char** argv) __attribute__((weak));
int runHsmGraphicsViewPropertyTest(int argc, char** argv) __attribute__((weak));
int runHsmGraphicsViewOverlapWarningTest(int argc, char** argv) __attribute__((weak));
int runHsmElementDragTest(int argc, char** argv) __attribute__((weak));
int runAutoGroupItemCursorTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionGripVisibilityTest(int argc, char** argv) __attribute__((weak));
int runSerializerPropertyTest(int argc, char** argv) __attribute__((weak));
int runHsmUidSerializationTest(int argc, char** argv) __attribute__((weak));
int runHsmLayoutSerializerTest(int argc, char** argv) __attribute__((weak));
int runFormatRoundTripIntegrationTest(int argc, char** argv) __attribute__((weak));
int runQtGeometryDeserializationTest(int argc, char** argv) __attribute__((weak));
int runQtGeometryPreservationTest(int argc, char** argv) __attribute__((weak));
int runPasteUnwrappedScxmlTest(int argc, char** argv) __attribute__((weak));
int runUnsavedChangesGuardTest(int argc, char** argv) __attribute__((weak));
int runWorkspaceViewCollisionPropertyTest(int argc, char** argv) __attribute__((weak));
int runWorkspaceViewDropPropertyTest(int argc, char** argv) __attribute__((weak));
int runWorkspaceViewCopyDecisionTest(int argc, char** argv) __attribute__((weak));
int runMainEditorControllerOpenProjectPropertyTest(int argc, char** argv) __attribute__((weak));
int runProjectImportReportPropertyTest(int argc, char** argv) __attribute__((weak));
int runDragDropUtilsPropertyTest(int argc, char** argv) __attribute__((weak));
int runSettingsControllerTest(int argc, char** argv) __attribute__((weak));
int runProjectControllerTest(int argc, char** argv) __attribute__((weak));
int runModificationHistoryControllerTest(int argc, char** argv) __attribute__((weak));
int runHsmElementDefaultSizeTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionAnchorPreservationTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionAnchorTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionPerpendicularEndpointTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionValidityTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionBoundingRectTest(int argc, char** argv) __attribute__((weak));
int runElementGridAlignmentPropertyTest(int argc, char** argv) __attribute__((weak));
int runElementGridAlignmentIntegrationTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionDuplicateRenderingPropertyTest(int argc, char** argv) __attribute__((weak));
int runHsmTransitionRegripOnResizePropertyTest(int argc, char** argv) __attribute__((weak));
int runHsmResizableElementChildOnEdgeTest(int argc, char** argv) __attribute__((weak));
int runHsmStateElementSelfTransitionTeardownTest(int argc, char** argv) __attribute__((weak));

int main(int argc, char** argv) {
    qputenv("QT_LOGGING_RULES", "*.debug=true;*.warning=false;");

    if (qEnvironmentVariableIsEmpty("HSM_IDE_TEST_SCXML_ROOT")) {
#ifdef HSM_IDE_TEST_SCXML_ROOT_DEFAULT
        qputenv("HSM_IDE_TEST_SCXML_ROOT", QByteArray(HSM_IDE_TEST_SCXML_ROOT_DEFAULT));
#else
        qputenv("HSM_IDE_TEST_SCXML_ROOT", QByteArray("tests/data/scxml"));
#endif
    }

    int result = 0;

    const TestRunner tests[] = {
        runModelTypesTest,
        runEntityIdGeneratorTest,
        runEntityIdGeneratorPropertyTest,
        runModelIntegrationPropertyTest,
        runStateMachineEntityTest,
        runRegularStateTest,
        runHistoryStateTest,
        runInitialStateTest,
        runFinalStateTest,
        runEntryPointTest,
        runExitPointTest,
        runTransitionTest,
        runModelActionsTest,
        runModelUtilsIncludePathTest,
        runMultipleActionsTest,
        runIncludeEntityTest,
        runModelRootStateTest,
        runModelElementsFactoryTest,
        runStateMachineModelTest,
        runParseErrorCollectorTest,
        runStateHierarchyRulesTest,
        runStateMachineSerializerSerializationTest,
        runStateMachineSerializerDeserializationTest,
        runAllElementsScxml2genJointTest,
        runFormatDetectionTest,
        runHsmGraphicsViewTest,
        runStateMachineEntityViewModelTest,
        runHsmGraphicsViewPropertyTest,
        runHsmGraphicsViewOverlapWarningTest,
        runHsmElementDragTest,
        runAutoGroupItemCursorTest,
        runHsmTransitionGripVisibilityTest,
        runSerializerPropertyTest,
        runHsmUidSerializationTest,
        runHsmLayoutSerializerTest,
        runFormatRoundTripIntegrationTest,
        runQtGeometryDeserializationTest,
        runQtGeometryPreservationTest,
        runPasteUnwrappedScxmlTest,
        runUnsavedChangesGuardTest,
        runWorkspaceViewCollisionPropertyTest,
        runWorkspaceViewDropPropertyTest,
        runWorkspaceViewCopyDecisionTest,
        runMainEditorControllerOpenProjectPropertyTest,
        runProjectImportReportPropertyTest,
        runDragDropUtilsPropertyTest,
        runSettingsControllerTest,
        runProjectControllerTest,
        runModificationHistoryControllerTest,
        runHsmElementDefaultSizeTest,
        runHsmTransitionAnchorPreservationTest,
        runHsmTransitionAnchorTest,
        runHsmTransitionPerpendicularEndpointTest,
        runHsmTransitionValidityTest,
        runHsmTransitionBoundingRectTest,
        runElementGridAlignmentPropertyTest,
        runElementGridAlignmentIntegrationTest,
        runHsmTransitionDuplicateRenderingPropertyTest,
        runHsmTransitionRegripOnResizePropertyTest,
        runHsmResizableElementChildOnEdgeTest,
        runHsmStateElementSelfTransitionTeardownTest,
    };

    for (const auto test : tests) {
        if (test != nullptr) {
            result |= test(argc, argv);
        }
    }

    return result;
}
