#pragma once
#include "core_types.h"
#include "core_string.h"
#include "chart.h"
#include "chart_editor_context.h"
#include "chart_editor_widgets.h"
#include "chart_editor_settings_gui.h"
#include "chart_editor_timeline.h"
#include "imgui/imgui_include.h"
#include "audio/audio_engine.h"

#include "test_gui_audio.h"
#include "test_gui_tja.h"

namespace PeepoDrumKit
{
	struct AsyncImportChartResult
	{
		enum class Outcome { Failed, DocumentChanged, Applied };

		std::string ChartFilePath;
		ChartProject Chart;
		std::string Error;
		std::vector<std::string> Warnings;
		u64 Revision = 0;
		b8 CreateBackup = false;

		static AsyncImportChartResult Read(std::string path, u64 revision);
		Outcome TryApply(ChartContext& context);
	};

	struct AsyncLoadSongResult
	{
		std::string SongFilePath;
		Audio::PCMSampleBuffer SampleBuffer;
		Audio::WaveformMipChain WaveformL, WaveformR;
	};

	struct ChartEditor
	{
	public:
		ChartEditor();
		~ChartEditor();

	public:
		void DrawFullscreenMenuBar();
		void DrawGui();
		void RestoreDefaultDockSpaceLayout(ImGuiID dockSpaceID);
		ApplicationHost::CloseResponse OnWindowCloseRequest();

	public:
		void UpdateApplicationWindowTitle(const ChartContext& context);

		void CreateNewChart(ChartContext& context);
		void CreateNewDifficulty(ChartContext& context, DifficultyType difficulty);
		b8 SaveChart(ChartContext& context, std::string_view filePath = "");
		b8 OpenChartSaveAsDialog(ChartContext& context);
		b8 TrySaveChartOrOpenSaveAsDialog(ChartContext& context);

		void StartAsyncImportingChartFile(std::string_view absoluteChartFilePath);
		void StartAsyncLoadingSongAudioFile(std::string_view absoluteAudioFilePath);
		void StartAsyncLoadingSongJacketFile(std::string_view absoluteJacketFilePath);
		void SetAndStartLoadingChartSongFileName(std::string_view relativeOrAbsoluteAudioFilePath, Undo::UndoHistory& undo);
		void SetAndStartLoadingSongJacketFileName(std::string_view relativeOrAbsoluteAudioFilePath, Undo::UndoHistory& undo);

		b8 OpenLoadChartFileDialog(ChartContext& context);
		b8 OpenLoadAudioFileDialog(Undo::UndoHistory& undo);
		b8 OpenLoadJacketFileDialog(Undo::UndoHistory& undo);

		void CheckOpenSaveConfirmationPopupThenCall(std::function<void()> onSuccess);
		void InternalUpdateAsyncLoading();

	private:
		ChartContext context = {};
		ChartTimeline timeline = {};
		ChartGamePreview gamePreview = {};

		std::future<AsyncImportChartResult> importChartFuture {};
		std::vector<std::string> importDiagnostics;
		bool showImportDiagnostics = false;
		std::future<AsyncLoadSongResult> loadSongFuture {};
		std::future<RasterizedBitmap> loadJacketFuture {};
		CPUStopwatch loadSongStopwatch = {};
		b8 createBackupOfOriginalTJABeforeOverwriteSave = false;
		b8 wasAudioEngineRunningIdleOnFocusLost = false;
		b8 tryToCloseApplicationOnNextFrame = false;

		b8 focusHelpWindowNextFrame = false;
		b8 focusUpdateNotesWindowNextFrame = false;
		b8 focusChartStatsWindowNextFrame = false;
		b8 focusSettingsWindowNextFrame = false;

		ChartHelpWindow helpWindow = {};
		ChartUpdateNotesWindow updateNotesWindow = {};
		ChartChartStatsWindow chartStatsWindow = {};
		ChartUndoHistoryWindow undoHistoryWindow = {};
		TempoCalculatorWindow tempoCalculatorWindow = {};
		ChartInspectorWindow chartInspectorWindow = {};
		ChartPropertiesWindow propertiesWindow = {};
		ChartTempoWindow tempoWindow = {};
		ChartLyricsWindow lyricsWindow = {};
		ChartSettingsWindow settingsWindow = {};
		AudioTestWindow audioTestWindow = {};
		TJATestWindow tjaTestWindow = {};

		struct ZoomPopupData
		{
			b8 IsOpen;
			Time TimeSinceOpen;
			Time TimeSinceLastChange;
			inline void Open() { IsOpen = true; TimeSinceOpen = TimeSinceLastChange = {}; }
			inline void OnChange() { TimeSinceLastChange = {}; }
		} zoomPopup = {};

		struct SaveConfirmationPopupData
		{
			b8 OpenOnNextFrame;
			std::function<void()> OnSuccessFunction;
		} saveConfirmationPopup = {};

		struct PerformanceData
		{
			b8 ShowOverlay;
			f32 FrameTimesMS[256];
			size_t FrameTimeIndex;
			size_t FrameTimeCount;
		} performance = {};
	};
}
