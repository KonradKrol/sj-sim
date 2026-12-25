QT       += core gui charts concurrent

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

CONFIG(release, debug|release): DEFINES += QT_NO_DEBUG_OUTPUT

# Keep generated compiler files out of the deployable executable directory.
# These are unavoidable build intermediates; release packages are assembled in
# a separate dist directory and contain none of them.
OBJECTS_DIR = .obj
MOC_DIR = .moc
RCC_DIR = .rcc
UI_DIR = .ui

win32: DEFINES += NOMINMAX

SOURCES += \
    source/simulation-v2/RandomSource.cpp \
    source/simulation-v2/HillSkillCurve.cpp \
    source/simulation-v2/QualityModel.cpp \
    source/simulation-v2/Weather.cpp \
    source/simulation-v2/WeatherPresets.cpp \
    source/simulation-v2/WeatherSetup.cpp \
    source/simulation-v2/FieldWindMeasurement.cpp \
    source/simulation-v2/FlightModel.cpp \
    source/simulation-v2/LandingModel.cpp \
    source/simulation-v2/Scoring.cpp \
    source/simulation-v2/Manipulation.cpp \
    source/simulation-v2/Engine.cpp \
    source/simulation-v2/ProfileBridge.cpp \
    source/simulation-v2/ProfileMigration.cpp \
    source/simulation-v2/ProfilePackRepository.cpp \
    source/simulation-v2/SimulationCatalog.cpp \
    source/simulation-v2/ProfileDraft.cpp \
    source/simulation-v2/JumpDraft.cpp \
    source/simulation-v2/GameSimulationBridge.cpp \
    source/hills/HillProfile.cpp \
    source/hills/HillStudioController.cpp \
    source/athletes/AthleteProfile.cpp \
    source/athletes/AthleteStudioController.cpp \
    source/simulator/ExperimentalSimulation.cpp \
    source/balance/BalanceLabModel.cpp \
    source/form-engine/FormEngine.cpp \
    source/form-engine/FormSimulation.cpp \
    source/form-engine/FormLab.cpp \
    source/form-engine/FormSession.cpp \
    source/balance/BalanceLabController.cpp \
    source/balance/BalanceRuntime.cpp \
    source/simulation-v2/WeatherCalibration.cpp \
    source/playground/PlaygroundAnalysis.cpp \
    source/playground/PlaygroundModel.cpp \
    source/playground/PlaygroundConfig.cpp \
    source/playground/PlaygroundController.cpp \
    source/playground/PlaygroundRunner.cpp \
    source/playground/PlaygroundIo.cpp \
    source/UI/ResultsShowing/ResultsHistoryWidget.cpp \
    source/seasons/ClassificationScoring.cpp \
    source/global/DataPack.cpp \
    source/global/CountryCodes.cpp \
    source/UI/AuthorWindow.cpp \
    source/UI/AppSettings/CountriesController.cpp \
    source/UI/AppSettings/CountriesEditorWindow.cpp \
    source/UI/AppSettings/JumpDataInfoChoiceDialog.cpp \
    source/UI/AppSettings/NewJumpsImportancePresetDialog.cpp \
    source/UI/Competition/CompetitionManagerWindow.cpp \
    source/UI/Competition/JumperCompetitionResultsWidget.cpp \
    source/UI/Competition/RandomWindConfigWindow.cpp \
    source/UI/Competition/Results/KOGroupResultsTableModel.cpp \
    source/UI/Competition/Results/ResultsTableModel.cpp \
    source/UI/Competition/Results/TeamResultsTreeModel.cpp \
    source/UI/Competition/StartList/StartListModel.cpp \
    source/UI/Competition/StartListByOtherCompetitionConfigWindow.cpp \
    source/UI/Competition/TeamsSquadsTreeModel.cpp \
    source/UI/Competition/TeamsSquadsTreeView.cpp \
    source/UI/DatabaseEditor/DatabaseItemsListView.cpp \
    source/UI/DatabaseEditor/ListModels/CalendarsListModel.cpp \
    source/UI/DatabaseEditor/ListModels/ClassificationsListModel.cpp \
    source/UI/DatabaseEditor/ListModels/CompetitionRulesListModel.cpp \
    source/UI/DatabaseEditor/ListModels/HillsListModel.cpp \
    source/UI/DatabaseEditor/ListModels/JumpersListModel.cpp \
    source/UI/DatabaseEditor/ListModels/JumpersListsListModel.cpp \
    source/UI/DatabaseEditor/ListModels/PointsForPlacesPresetsListModel.cpp \
    source/UI/DatabaseEditor/ListModels/SeasonHillsListModel.cpp \
    source/UI/DatabaseEditor/ListModels/SeasonJumpersListModel.cpp \
    source/UI/EditorWidgets/ClassificationEditorWidget.cpp \
    source/UI/EditorWidgets/CompetitionRulesEditorWidget.cpp \
    source/UI/EditorWidgets/EditStartListWithJumpersListsWindow.cpp \
    source/UI/EditorWidgets/InrunSnowGeneratorSettingsEditorWidget.cpp \
    source/UI/EditorWidgets/JumpersListEditorWindow.cpp \
    source/UI/EditorWidgets/JumpersListsListItemWidget.cpp \
    source/UI/EditorWidgets/KOSystem/KOGroupEditorWidget.cpp \
    source/UI/EditorWidgets/KOSystem/KOGroupInfoWidget.cpp \
    source/UI/EditorWidgets/KOSystem/KOGroupsListView.cpp \
    source/UI/EditorWidgets/PointsForPlacesPresetEditorWidget.cpp \
    source/UI/EditorWidgets/RoundInfoEditorWidget.cpp \
    source/UI/EditorWidgets/TeamsEditing/Models/PointsForPlacesTableModel.cpp \
    source/UI/EditorWidgets/TeamsEditing/Models/TeamJumpersListModel.cpp \
    source/UI/EditorWidgets/TeamsEditing/TeamEditorWidget.cpp \
    source/UI/EditorWidgets/WindsGeneratorSettingsEditorWidget.cpp \
    source/UI/EditorWidgets/WindsGeneratorSettingsWidgetInputItem.cpp \
    source/UI/FormGenerator/JumperFormGeneratorsSettingsTableModel.cpp \
    source/UI/FormGenerator/JumpersFormGeneratorConfigWindow.cpp \
    source/UI/HelpWindow.cpp \
    source/UI/JumpManipulation/JumpManipulatorConfigWindow.cpp \
    source/UI/ResultsShowing/JumpDataDetailedInfoWindow.cpp \
    source/UI/Competition/CompetitionConfigWindow.cpp \
    source/UI/ResultsShowing/JumpWindInfoWidget.cpp \
    source/UI/ResultsShowing/JumpWindInfoWidgetItem.cpp \
    source/UI/Seasons/CalendarEditor/CalendarEditorTableModel.cpp \
    source/UI/Seasons/CalendarEditor/CalendarEditorWidget.cpp \
    source/UI/Seasons/CalendarEditor/MultipleTrainingsEditDialog.cpp \
    source/UI/Seasons/CalendarEditor/MultipleTrialRoundsEditDialog.cpp \
    source/UI/Seasons/Classifications/ClassificationResultsTableModel.cpp \
    source/UI/Seasons/Classifications/ClassificationResultsTableView.cpp \
    source/UI/Seasons/CompetitionInfoEditorWidget.cpp \
    source/UI/Seasons/ItemModels/ClassificationsArchiveListModel.cpp \
    source/UI/Seasons/ItemModels/CompetitionsArchiveListModel.cpp \
    source/UI/Seasons/ItemModels/SimulationSavesListModel.cpp \
    source/UI/Seasons/NewSeasonConfiguratorWindow.cpp \
    source/UI/Seasons/NewSimulationSaveConfigurationWindow.cpp \
    source/UI/Seasons/SimulationSaveInfoWidget.cpp \
    source/UI/Seasons/SimulationSaveManagerWindow.cpp \
    source/UI/Seasons/SimulationSavesWindow.cpp \
    source/UI/Seasons/Stats/ApperanceInClassificationWindow.cpp \
    source/UI/Seasons/Stats/FilteringWidgets/ClassificationsCheckBoxesWidget.cpp \
    source/UI/Seasons/Stats/FilteringWidgets/CompetitionsRangeComboBoxesWidget.cpp \
    source/UI/Seasons/Stats/FilteringWidgets/HillTypesCheckBoxesWidget.cpp \
    source/UI/Seasons/Stats/FilteringWidgets/SerieTypesComboBoxesWidget.cpp \
    source/UI/Seasons/Stats/JumperStatsWindow.cpp \
    source/UI/Seasons/Stats/Models/GeneralClassificationTableModel.cpp \
    source/UI/Seasons/Stats/Models/SimulationRatingTableModel.cpp \
    source/UI/Seasons/Stats/Models/SimulationRecordsTableModel.cpp \
    source/UI/Seasons/Stats/SimulationRatingsWindow.cpp \
    source/UI/SingleJumps/SingleJumpsConfigWindow.cpp \
    source/UI/EditorWidgets/SimulationProfileEditor.cpp \
    source/UI/EditorWidgets/WeatherSetupEditor.cpp \
    source/UI/AppSettings/AppSettingsWindow.cpp \
    source/UI/DatabaseEditor/DatabaseEditorWindow.cpp \
    source/UI/EditorWidgets/CharacteristicsEditor.cpp \
    source/UI/EditorWidgets/Dialogs/CharacteristicInputDialog.cpp \
    source/UI/EditorWidgets/HillEditorWidget.cpp \
    source/UI/EditorWidgets/JumperEditorWidget.cpp \
    source/UI/SingleJumps/SingleJumpsResultsTableModel.cpp \
    source/UI/SingleJumps/SingleJumpsResultsTableSortDialog.cpp \
    source/UI/SingleJumps/SingleJumpsResultsWindow.cpp \
    source/UI/ThanksWindow.cpp \
    source/competitions/AbstractCompetitionManager.cpp \
    source/competitions/CompetitionInfo.cpp \
    source/competitions/PausedCompetition.cpp \
    source/competitions/CompetitionManagers/KORoundManager.cpp \
    source/competitions/CompetitionManagers/TeamCompetitionManager.cpp \
    source/competitions/CompetitionResults.cpp \
    source/competitions/CompetitionRules.cpp \
    source/competitions/CompetitionSingleResult.cpp \
    source/competitions/CompetitionManagers/IndividualCompetitionManager.cpp \
    source/competitions/KOSystem/KOGroup.cpp \
    source/competitions/RoundInfo.cpp \
    source/competitions/StartListCompetitorStatus.cpp \
    source/form-generator/JumperFormGenerator.cpp \
    source/form-generator/JumperFormGeneratorSettings.cpp \
    source/form-generator/JumperFormGeneratorSettingsPreset.cpp \
    source/form-generator/JumperFormTendence.cpp \
    source/global/Country.cpp \
    source/global/CountryFlagsManager.cpp \
    source/global/GlobalAppSettings.cpp \
    source/global/GlobalDatabase.cpp \
    source/global/GlobalSimulationSettings.cpp \
    source/global/GlobalTranslators.cpp \
    source/global/IdentifiableObjectsStorage.cpp \
    source/global/JumpDataInfoChoice.cpp \
    source/global/JumpsImportancePreset.cpp \
    source/global/PointsForPlacesPreset.cpp \
    source/global/TreeItem.cpp \
    source/global/Uuid.cpp \
    source/main.cpp \
    source/UI/mainwindow.cpp \
    source/seasons/ClassificationSingleResult.cpp \
    source/seasons/SaveJumpersList.cpp \
    source/seasons/Season.cpp \
    source/seasons/SeasonCalendar.cpp \
    source/seasons/SeasonCalendarPreset.cpp \
    source/seasons/SimulationSave.cpp \
    source/seasons/Classification.cpp \
    source/simulator/Characteristic.cpp \
    source/simulator/Hill.cpp \
    source/simulator/InrunSnowGenerator.cpp \
    source/simulator/JumpData.cpp \
    source/simulator/JumpManipulator.cpp \
    source/simulator/JumpSimulationData.cpp \
    source/simulator/JumpSimulator.cpp \
    source/simulator/Jumper.cpp \
    source/simulator/JumperSkills.cpp \
    source/simulator/Landing.cpp \
    source/simulator/Team.cpp \
    source/simulator/Wind.cpp \
    source/simulator/WindsCalculator.cpp \
    source/simulator/wind-generation/WindGenerationSettings.cpp \
    source/simulator/wind-generation/WindsGenerator.cpp \
    source/single-jumps/SingleJumpsManager.cpp \
    source/utilities/ClassWithCharacteristics.cpp \
    source/global/MyRandom.cpp \
    source/utilities/Identifiable.cpp \
    source/utilities/functions.cpp

HEADERS += \
    source/simulation-v2/RandomSource.h \
    source/simulation-v2/HillSkillCurve.h \
    source/simulation-v2/QualityModel.h \
    source/simulation-v2/Weather.h \
    source/simulation-v2/WeatherPresets.h \
    source/simulation-v2/WeatherSetup.h \
    source/simulation-v2/FieldWindMeasurement.h \
    source/simulation-v2/FlightModel.h \
    source/simulation-v2/LandingModel.h \
    source/simulation-v2/Scoring.h \
    source/simulation-v2/Manipulation.h \
    source/simulation-v2/Engine.h \
    source/simulation-v2/ProfileBridge.h \
    source/simulation-v2/ProfileMigration.h \
    source/simulation-v2/ProfilePackRepository.h \
    source/simulation-v2/SimulationCatalog.h \
    source/simulation-v2/ProfileDraft.h \
    source/simulation-v2/JumpDraft.h \
    source/hills/HillProfile.h \
    source/hills/HillStudioController.h \
    source/athletes/AthleteProfile.h \
    source/athletes/AthleteStudioController.h \
    source/simulator/ExperimentalSimulation.h \
    source/balance/BalanceLabModel.h \
    source/form-engine/FormEngine.h \
    source/form-engine/FormSimulation.h \
    source/form-engine/FormLab.h \
    source/form-engine/FormSession.h \
    source/balance/BalanceLabController.h \
    source/balance/BalanceRuntime.h \
    source/simulation-v2/WeatherCalibration.h \
    source/playground/PlaygroundModel.h \
    source/playground/PlaygroundExperiment.h \
    source/playground/PlaygroundController.h \
    source/seasons/SimulationSaveListOrder.h \
    source/UI/ResultsShowing/ResultsHistoryWidget.h \
    source/competitions/CompetitionAdvancement.h \
    source/competitions/PausedCompetition.h \
    source/competitions/PlaceMovement.h \
    source/seasons/ClassificationScoring.h \
    source/global/DataPack.h \
    source/global/CountryCodes.h \
    source/UI/AuthorWindow.h \
    source/UI/ResponsiveWindowUtils.h \
    source/UI/AppSettings/CountriesController.h \
    source/UI/AppSettings/CountriesEditorWindow.h \
    source/UI/AppSettings/JumpDataInfoChoiceDialog.h \
    source/UI/AppSettings/NewJumpsImportancePresetDialog.h \
    source/UI/Competition/CompetitionManagerWindow.h \
    source/UI/Competition/JumperCompetitionResultsWidget.h \
    source/UI/Competition/RandomWindConfigWindow.h \
    source/UI/Competition/Results/KOGroupResultsTableModel.h \
    source/UI/Competition/Results/ResultsTableModel.h \
    source/UI/Competition/Results/TeamResultsTreeModel.h \
    source/UI/Competition/StartList/StartListModel.h \
    source/UI/Competition/StartListByOtherCompetitionConfigWindow.h \
    source/UI/Competition/TeamsSquadsTreeModel.h \
    source/UI/Competition/TeamsSquadsTreeView.h \
    source/UI/DatabaseEditor/DatabaseItemsListView.h \
    source/UI/DatabaseEditor/ListModels/CalendarsListModel.h \
    source/UI/DatabaseEditor/ListModels/ClassificationsListModel.h \
    source/UI/DatabaseEditor/ListModels/CompetitionRulesListModel.h \
    source/UI/DatabaseEditor/ListModels/HillsListModel.h \
    source/UI/DatabaseEditor/ListModels/JumpersListModel.h \
    source/UI/DatabaseEditor/ListModels/JumpersListsListModel.h \
    source/UI/DatabaseEditor/ListModels/PointsForPlacesPresetsListModel.h \
    source/UI/DatabaseEditor/ListModels/SeasonHillsListModel.h \
    source/UI/DatabaseEditor/ListModels/SeasonJumpersListModel.h \
    source/UI/EditorWidgets/ClassificationEditorWidget.h \
    source/UI/EditorWidgets/CompetitionRulesEditorWidget.h \
    source/UI/EditorWidgets/EditStartListWithJumpersListsWindow.h \
    source/UI/EditorWidgets/InrunSnowGeneratorSettingsEditorWidget.h \
    source/UI/EditorWidgets/JumpersListEditorWindow.h \
    source/UI/EditorWidgets/JumpersListsListItemWidget.h \
    source/UI/EditorWidgets/KOSystem/KOGroupEditorWidget.h \
    source/UI/EditorWidgets/KOSystem/KOGroupInfoWidget.h \
    source/UI/EditorWidgets/KOSystem/KOGroupsListView.h \
    source/UI/EditorWidgets/PointsForPlacesPresetEditorWidget.h \
    source/UI/EditorWidgets/RoundInfoEditorWidget.h \
    source/UI/EditorWidgets/TeamsEditing/Models/PointsForPlacesTableModel.h \
    source/UI/EditorWidgets/TeamsEditing/Models/TeamJumpersListModel.h \
    source/UI/EditorWidgets/TeamsEditing/TeamEditorWidget.h \
    source/UI/EditorWidgets/WindsGeneratorSettingsEditorWidget.h \
    source/UI/EditorWidgets/WindsGeneratorSettingsWidgetInputItem.h \
    source/UI/FormGenerator/JumperFormGeneratorsSettingsTableModel.h \
    source/UI/FormGenerator/JumpersFormGeneratorConfigWindow.h \
    source/UI/HelpWindow.h \
    source/UI/JumpManipulation/JumpManipulatorConfigWindow.h \
    source/UI/ResultsShowing/JumpDataDetailedInfoWindow.h \
    source/UI/Competition/CompetitionConfigWindow.h \
    source/UI/ResultsShowing/JumpWindInfoWidget.h \
    source/UI/ResultsShowing/JumpWindInfoWidgetItem.h \
    source/UI/Seasons/CalendarEditor/CalendarEditorTableModel.h \
    source/UI/Seasons/CalendarEditor/CalendarEditorWidget.h \
    source/UI/Seasons/CalendarEditor/MultipleTrainingsEditDialog.h \
    source/UI/Seasons/CalendarEditor/MultipleTrialRoundsEditDialog.h \
    source/UI/Seasons/Classifications/ClassificationResultsTableModel.h \
    source/UI/Seasons/Classifications/ClassificationResultsTableView.h \
    source/UI/Seasons/CompetitionInfoEditorWidget.h \
    source/UI/Seasons/ItemModels/ClassificationsArchiveListModel.h \
    source/UI/Seasons/ItemModels/CompetitionsArchiveListModel.h \
    source/UI/Seasons/ItemModels/SimulationSavesListModel.h \
    source/UI/Seasons/NewSeasonConfiguratorWindow.h \
    source/UI/Seasons/NewSimulationSaveConfigurationWindow.h \
    source/UI/Seasons/SimulationSaveInfoWidget.h \
    source/UI/Seasons/SimulationSaveManagerWindow.h \
    source/UI/Seasons/SimulationSavesWindow.h \
    source/UI/Seasons/Stats/ApperanceInClassificationWindow.h \
    source/UI/Seasons/Stats/FilteringWidgets/ClassificationsCheckBoxesWidget.h \
    source/UI/Seasons/Stats/FilteringWidgets/CompetitionsRangeComboBoxesWidget.h \
    source/UI/Seasons/Stats/FilteringWidgets/HillTypesCheckBoxesWidget.h \
    source/UI/Seasons/Stats/FilteringWidgets/SerieTypesComboBoxesWidget.h \
    source/UI/Seasons/Stats/JumperStatsWindow.h \
    source/UI/Seasons/Stats/Models/GeneralClassificationTableModel.h \
    source/UI/Seasons/Stats/Models/SimulationRatingTableModel.h \
    source/UI/Seasons/Stats/Models/SimulationRecordsTableModel.h \
    source/UI/Seasons/Stats/SimulationRatingsWindow.h \
    source/UI/SingleJumps/SingleJumpsConfigWindow.h \
    source/UI/EditorWidgets/SimulationProfileEditor.h \
    source/UI/EditorWidgets/WeatherSetupEditor.h \
    source/UI/AppSettings/AppSettingsWindow.h \
    source/UI/DatabaseEditor/DatabaseEditorWindow.h \
    source/UI/EditorWidgets/CharacteristicsEditor.h \
    source/UI/EditorWidgets/Dialogs/CharacteristicInputDialog.h \
    source/UI/EditorWidgets/HillEditorWidget.h \
    source/UI/EditorWidgets/JumperEditorWidget.h \
    source/UI/SingleJumps/SingleJumpsResultsTableModel.h \
    source/UI/SingleJumps/SingleJumpsResultsTableSortDialog.h \
    source/UI/SingleJumps/SingleJumpsResultsWindow.h \
    source/UI/ThanksWindow.h \
    source/UI/mainwindow.h \
    source/competitions/AbstractCompetitionManager.h \
    source/competitions/CompetitionInfo.h \
    source/competitions/CompetitionManagers/KORoundManager.h \
    source/competitions/CompetitionManagers/TeamCompetitionManager.h \
    source/competitions/CompetitionResults.h \
    source/competitions/CompetitionRules.h \
    source/competitions/CompetitionSingleResult.h \
    source/competitions/CompetitionManagers/IndividualCompetitionManager.h \
    source/competitions/KOSystem/KOGroup.h \
    source/competitions/RoundInfo.h \
    source/competitions/StartListCompetitorStatus.h \
    source/form-generator/JumperFormGenerator.h \
    source/form-generator/JumperFormGeneratorSettings.h \
    source/form-generator/JumperFormGeneratorSettingsPreset.h \
    source/form-generator/JumperFormTendence.h \
    source/global/Country.h \
    source/global/CountryFlagsManager.h \
    source/global/GlobalAppSettings.h \
    source/global/GlobalDatabase.h \
    source/global/GlobalSimulationSettings.h \
    source/global/GlobalTranslators.h \
    source/global/IdentifiableObjectsStorage.h \
    source/global/JumpDataInfoChoice.h \
    source/global/JumpsImportancePreset.h \
    source/UI/EditorWidgets/ConfigSelections.h \
    source/UI/EditorWidgets/WindMeasurementChoice.h \
    source/global/PointsForPlacesPreset.h \
    source/global/TreeItem.h \
    source/global/Uuid.h \
    source/seasons/ClassificationSingleResult.h \
    source/seasons/SaveJumpersList.h \
    source/seasons/Season.h \
    source/seasons/SeasonCalendar.h \
    source/seasons/SeasonCalendarPreset.h \
    source/seasons/SimulationSave.h \
    source/seasons/Classification.h \
    source/simulator/Characteristic.h \
    source/simulator/Hill.h \
    source/simulator/InrunSnowGenerator.h \
    source/simulator/JumpData.h \
    source/simulator/JumpManipulator.h \
    source/simulator/JumpSimulationData.h \
    source/simulator/JumpSimulator.h \
    source/simulator/Jumper.h \
    source/simulator/JumperSkills.h \
    source/simulator/Landing.h \
    source/simulator/Team.h \
    source/simulator/Wind.h \
    source/simulator/WindsCalculator.h \
    source/simulator/wind-generation/WindGenerationSettings.h \
    source/simulator/wind-generation/WindsGenerator.h \
    source/single-jumps/SingleJumpsManager.h \
    source/utilities/ClassWithCharacteristics.h \
    source/global/MyRandom.h \
    source/utilities/Identifiable.h \
    source/utilities/functions.h

FORMS += \
    source/UI/AppSettings/CountriesEditorWindow.ui \
    source/UI/AppSettings/JumpDataInfoChoiceDialog.ui \
    source/UI/AppSettings/NewJumpsImportancePresetDialog.ui \
    source/UI/Competition/CompetitionManagerWindow.ui \
    source/UI/Competition/JumperCompetitionResultsWidget.ui \
    source/UI/Competition/RandomWindConfigWindow.ui \
    source/UI/Competition/StartListByOtherCompetitionConfigWindow.ui \
    source/UI/Competition/TeamsSquadsTreeView.ui \
    source/UI/DatabaseEditor/DatabaseItemsListView.ui \
    source/UI/EditorWidgets/ClassificationEditorWidget.ui \
    source/UI/EditorWidgets/CompetitionRulesEditorWidget.ui \
    source/UI/EditorWidgets/EditStartListWithJumpersListsWindow.ui \
    source/UI/EditorWidgets/InrunSnowGeneratorSettingsEditorWidget.ui \
    source/UI/EditorWidgets/JumpersListEditorWindow.ui \
    source/UI/EditorWidgets/JumpersListsListItemWidget.ui \
    source/UI/EditorWidgets/KOSystem/KOGroupEditorWidget.ui \
    source/UI/EditorWidgets/KOSystem/KOGroupInfoWidgetui \
    source/UI/EditorWidgets/KOSystem/KOGroupsListView.ui \
    source/UI/EditorWidgets/PointsForPlacesPresetEditorWidget.ui \
    source/UI/EditorWidgets/RoundInfoEditorWidget.ui \
    source/UI/EditorWidgets/TeamsEditing/TeamEditorWidget.ui \
    source/UI/EditorWidgets/WindsGeneratorSettingsEditorWidget.ui \
    source/UI/EditorWidgets/WindsGeneratorSettingsWidgetInputItem.ui \
    source/UI/FormGenerator/JumpersFormGeneratorConfigWindow.ui \
    source/UI/HelpWindow.ui \
    source/UI/JumpManipulation/JumpManipulatorConfigWindow.ui \
    source/UI/ResultsShowing/JumpDataDetailedInfoWindow.ui \
    source/UI/Competition/CompetitionConfigWindow.ui \
    source/UI/ResultsShowing/JumpWindInfoWidget.ui \
    source/UI/ResultsShowing/JumpWindInfoWidgetItem.ui \
    source/UI/Seasons/CalendarEditor/CalendarEditorWidget.ui \
    source/UI/Seasons/CalendarEditor/MultipleTrainingsEditDialog.ui \
    source/UI/Seasons/CalendarEditor/MultipleTrialRoundsEditDialog.ui \
    source/UI/Seasons/Classifications/ClassificationResultsTableView.ui \
    source/UI/Seasons/CompetitionInfoEditorWidget.ui \
    source/UI/Seasons/NewSeasonConfiguratorWindow.ui \
    source/UI/Seasons/NewSimulationSaveConfigurationWindow.ui \
    source/UI/Seasons/SimulationSaveInfoWidget.ui \
    source/UI/Seasons/SimulationSaveManagerWindow.ui \
    source/UI/Seasons/SimulationSavesWindow.ui \
    source/UI/Seasons/Stats/ApperanceInClassificationWindow.ui \
    source/UI/Seasons/Stats/FilteringWidgets/ClassificationsCheckBoxesWidget.ui \
    source/UI/Seasons/Stats/FilteringWidgets/CompetitionsRangeComboBoxesWidget.ui \
    source/UI/Seasons/Stats/FilteringWidgets/HillTypesCheckBoxesWidget.ui \
    source/UI/Seasons/Stats/FilteringWidgets/SerieTypesComboBoxesWidget.ui \
    source/UI/Seasons/Stats/JumperStatsWindow.ui \
    source/UI/Seasons/Stats/SimulationRatingsWindow.ui \
    source/UI/SingleJumps/SingleJumpsConfigWindow.ui \
    source/UI/AppSettings/AppSettingsWindow.ui \
    source/UI/DatabaseEditor/DatabaseEditorWindow.ui \
    source/UI/EditorWidgets/CharacteristicsEditor.ui \
    source/UI/EditorWidgets/Dialogs/CharacteristicInputDialog.ui \
    source/UI/EditorWidgets/HillEditorWidget.ui \
    source/UI/EditorWidgets/JumperEditorWidget.ui \
    source/UI/SingleJumps/SingleJumpsResultsTableSortDialog.ui \
    source/UI/SingleJumps/SingleJumpsResultsWindow.ui \
    source/UI/ThanksWindow.ui \
    source/UI/mainwindow.ui

TRANSLATIONS += \
    translations/translation_en.ts \
    translations/translation_cs.ts

win32:RC_ICONS = sj-sim.ico

# macOS: one universal bundle for Apple Silicon and Intel. Qt 6.8 requires macOS 12.
# scripts/package-macos.sh adds the icon, Resources and bundle metadata after the build.
macx {
    QMAKE_APPLE_DEVICE_ARCHS = x86_64 arm64
    QMAKE_MACOSX_DEPLOYMENT_TARGET = 12.0
    QMAKE_TARGET_BUNDLE_PREFIX = io.github.konradkrol
    # Qt 6.8.3 qyieldcpu.h calls __yield without a declaration; recent Apple clang makes
    # that an error. Keep it a warning until the Qt version is raised.
    QMAKE_CXXFLAGS += -Wno-error=implicit-function-declaration
    # Qt 6.8.3 still links the AGL framework, which recent macOS SDKs no longer contain.
    QMAKE_LIBS_OPENGL = -framework OpenGL
}

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

DISTFILES += \
    flaticon_authors \
    flags_author \
    sj-sim.png \
    sj-sim.ico \
    userData/GlobalDatabase/globalCompetitionsRules.json \
    userData/GlobalDatabase/globalHills.json \
    userData/GlobalDatabase/globalJumpers.json \
    userData/Settings/appSettings.json \
    README.md

RESOURCES += \
    source/UI/Quick/QuickCalendarDates.cpp \
assets.qrc

# Qt 5 defined QT_CHARTS_USE_NAMESPACE and friends in qchartglobal.h; Qt 6 removed them.
greaterThan(QT_MAJOR_VERSION, 5): DEFINES += QT_CHARTS_BEGIN_NAMESPACE= QT_CHARTS_END_NAMESPACE= QT_CHARTS_USE_NAMESPACE=

# Optional migration: qmake CONFIG+=competition_quick. Widgets-only builds stay supported.
contains(CONFIG, competition_quick) {
    QT += qml quick quickwidgets quickcontrols2
    DEFINES += SJ_COMPETITION_QUICK
    SOURCES += source/UI/Competition/Quick/CompetitionQuickBridge.cpp \
        source/UI/Competition/Quick/CompetitionLiveBridge.cpp
    HEADERS += source/UI/Competition/Quick/CompetitionQuickBridge.h \
        source/UI/Competition/Quick/CompetitionLiveBridge.h
    RESOURCES += source/UI/Competition/Quick/competition-quick.qrc
}

contains(CONFIG, competition_quick_smoke) {
    !contains(CONFIG, competition_quick): error(competition_quick_smoke requires competition_quick)
    QT += testlib
    TARGET = sj-sim-quick-smoke
    SOURCES -= source/main.cpp
    SOURCES += tests/competition-quick-smoke.cpp
}

# The full Qt Quick interface is the default on this feature branch.
# CONFIG+=widgets_only retains the original Widgets build without Quick dependencies.
!contains(CONFIG, widgets_only):!contains(CONFIG, competition_quick) {
    QT += qml quick quickwidgets quickcontrols2
    DEFINES += SJ_QUICK_UI
    SOURCES += source/UI/Quick/QuickUi.cpp \
        source/UI/Quick/QuickBridge.cpp \
        source/UI/Quick/LocalMcp.cpp \
        source/UI/Quick/QuickTableModel.cpp \
        source/UI/Quick/QuickPlot.cpp \
        source/UI/Quick/QuickSurface.cpp \
        source/UI/Quick/QuickCalendar.cpp \
        source/UI/Quick/QuickCalendarDates.cpp \
        source/UI/Quick/QuickRoster.cpp \
        source/UI/Quick/Jump3DView.cpp \
        source/UI/Quick/Jump3DSound.cpp \
        source/UI/Quick/Jump3DTrial.cpp \
        source/jump3d/HillCertificate.cpp \
        source/jump3d/HillGeometry.cpp \
        source/jump3d/SkierPose.cpp \
        source/jump3d/Tumble.cpp \
        source/jump3d/JumpAnimation.cpp \
        source/jump3d/Mesh.cpp \
        source/jump3d/SkierModel.cpp \
        source/jump3d/HillScene.cpp source/jump3d/Surroundings.cpp source/jump3d/Supporter.cpp \
        source/jump3d/Scenery.cpp \
        source/jump3d/Crowd.cpp source/jump3d/Fan.cpp \
        source/jump3d/CrowdSound.cpp \
        source/jump3d/JumperSound.cpp source/jump3d/Struggle.cpp source/jump3d/WeatherSound.cpp \
        source/jump3d/SoundDevice.cpp \
        source/jump3d/Ceremony.cpp \
        source/jump3d/Renderer.cpp \
        source/jump3d/Cameras.cpp \
        source/jump3d/Pair.cpp source/jump3d/Programme.cpp source/jump3d/Jingle.cpp \
        source/broadcast/Forecast.cpp source/broadcast/Lands.cpp source/broadcast/Sample.cpp source/broadcast/Analyst.cpp source/broadcast/Patterns.cpp source/broadcast/Studio.cpp source/UI/Quick/QuickBroadcast.cpp
    HEADERS += source/UI/Quick/Jump3DView.h source/UI/Quick/Jump3DSound.h source/UI/Quick/Jump3DTrial.h source/UI/Quick/Jump3DScript.h \
        source/jump3d/HillCertificate.h source/jump3d/HillGeometry.h source/jump3d/SkierPose.h source/jump3d/Tumble.h source/jump3d/JumpAnimation.h source/jump3d/Mesh.h \
        source/jump3d/HillScene.h source/jump3d/Surroundings.h source/jump3d/Supporter.h source/jump3d/Crowd.h source/jump3d/CrowdSound.h source/jump3d/JumperSound.h source/jump3d/Struggle.h source/jump3d/SoundParts.h source/jump3d/WeatherSound.h source/jump3d/SoundDevice.h source/jump3d/Ceremony.h source/jump3d/Scenery.h source/jump3d/Renderer.h source/jump3d/Cameras.h source/jump3d/Pair.h source/jump3d/Programme.h source/jump3d/Jingle.h
    HEADERS += source/broadcast/Chronicle.h source/broadcast/Lands.h source/broadcast/Plan.h source/broadcast/Sample.h source/broadcast/Analyst.h source/broadcast/Studio.h source/UI/Quick/QuickBroadcast.h
    RESOURCES += source/jump3d/jump3d.qrc
    unix:!macx: LIBS += -ldl -lpthread
    HEADERS += source/UI/Quick/QuickWindProfile.h source/UI/Quick/QuickView.h source/UI/Quick/QuickRaceStats.h source/UI/Quick/QuickRaceStandings.h source/UI/Quick/QuickUi.h source/UI/Quick/QuickPlot.h source/UI/Quick/QuickSurface.h source/UI/Quick/QuickCalendar.h source/UI/Quick/QuickRoster.h
    RESOURCES += source/UI/Quick/quick-ui.qrc
}

contains(CONFIG, quick_ui_smoke) {
    contains(CONFIG, widgets_only): error(quick_ui_smoke requires the Qt Quick interface)
    QT += testlib
    win32: LIBS += -luser32
    TARGET = sj-sim-ui-smoke
    SOURCES -= source/main.cpp
    SOURCES += tests/quick-ui-smoke.cpp
}

SOURCES += source/global/UserDataPaths.cpp
HEADERS += source/global/UserDataPaths.h source/global/AppPaths.h

SOURCES += source/global/ResourceBundle.cpp
HEADERS += source/global/ResourceBundle.h

SOURCES += source/UI/Library/ResourceLibraryWindow.cpp
HEADERS += source/UI/Library/ResourceLibraryWindow.h

SOURCES += source/UI/ResultsImage/ResultsImage.cpp
HEADERS += source/UI/ResultsImage/ResultsImage.h
SOURCES += source/UI/Notice.cpp
HEADERS += source/UI/Notice.h

# Discord publishing uses Qt Network only (no bundled Discord library).
QT += network
SOURCES += source/global/DiscordWebhook.cpp
HEADERS += source/global/DiscordWebhook.h
