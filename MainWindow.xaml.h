#pragma once

#include "MainWindow.g.h"
#include "ECGProcessor.h"
#include <memory>

namespace winrt::ECGAnalysisWin::implementation
{
    struct FeatureItem : winrt::implements<FeatureItem, winrt::Windows::Foundation::IInspectable>
    {
        // Simple view model for feature list display.
        FeatureItem(hstring type, hstring time, hstring amplitude)
            : m_type(type), m_time(time), m_amplitude(amplitude) {}

        hstring Type() { return m_type; }
        hstring Time() { return m_time; }
        hstring Amplitude() { return m_amplitude; }

    private:
        hstring m_type;
        hstring m_time;
        hstring m_amplitude;
    };

    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        void LoadImageButton_Click(winrt::Windows::Foundation::IInspectable const& sender, 
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void AnalyzeButton_Click(winrt::Windows::Foundation::IInspectable const& sender, 
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void ExportCSVButton_Click(winrt::Windows::Foundation::IInspectable const& sender, 
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void ExportJSONButton_Click(winrt::Windows::Foundation::IInspectable const& sender, 
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);
        void ClearButton_Click(winrt::Windows::Foundation::IInspectable const& sender, 
            winrt::Microsoft::UI::Xaml::RoutedEventArgs const& e);

    private:
        // Processor and cached analysis state.
        std::unique_ptr<ECGProcessor> m_processor;
        std::wstring m_currentImagePath;
        ECGAnalysisResult m_currentResult;
        bool m_hasResults;
        winrt::apartment_context m_uiThread;

        void UpdateStatus(const std::wstring& message);
        void UpdateProgress(int progress);
        void DisplayResults(const ECGAnalysisResult& result);
        void ClearResults();
        winrt::Windows::Foundation::IAsyncAction LoadImageAsync(std::wstring filePath);
        winrt::Windows::Foundation::IAsyncAction AnalyzeAsync();
    };
}

namespace winrt::ECGAnalysisWin::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
