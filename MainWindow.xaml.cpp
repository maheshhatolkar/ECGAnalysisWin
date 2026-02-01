#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Pickers.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <sstream>
#include <iomanip>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Windows::Storage;
using namespace Windows::Storage::Pickers;
using namespace Windows::Storage::Streams;

namespace
{
    HWND GetWindowFromWindowId(winrt::Microsoft::UI::WindowId windowId)
    {
        // Helper to bridge WinUI WindowId to HWND for pickers.
        return reinterpret_cast<HWND>(windowId.Value);
    }
}

namespace winrt::ECGAnalysisWin::implementation
{
    MainWindow::MainWindow()
        : m_processor(std::make_unique<ECGProcessor>())
        , m_hasResults(false)
    {
        // Wire up progress updates from the analysis pipeline.
        m_processor->SetProgressCallback([this](int progress) {
            DispatcherQueue().TryEnqueue([this, progress]() {
                UpdateProgress(progress);
            });
        });
    }

    void MainWindow::UpdateStatus(const std::wstring& message)
    {
        StatusText().Text(message);
    }

    void MainWindow::UpdateProgress(int progress)
    {
        if (progress == 0)
        {
            AnalysisProgressBar().Visibility(Visibility::Visible);
            AnalysisProgressBar().Value(0);
        }
        else if (progress >= 100)
        {
            AnalysisProgressBar().Visibility(Visibility::Collapsed);
            AnalysisProgressBar().Value(0);
        }
        else
        {
            AnalysisProgressBar().Visibility(Visibility::Visible);
            AnalysisProgressBar().Value(progress);
        }
    }

    Windows::Foundation::IAsyncAction MainWindow::LoadImageAsync(std::wstring filePath)
    {
        try
        {
            // Load image data for preview display.
            auto file = co_await StorageFile::GetFileFromPathAsync(filePath);
            auto stream = co_await file.OpenAsync(FileAccessMode::Read);
            
            auto bitmap = Microsoft::UI::Xaml::Media::Imaging::BitmapImage();
            co_await bitmap.SetSourceAsync(stream);
            
            ECGImagePreview().Source(bitmap);
            
            std::wstring info = L"File: " + std::wstring(file.Name()) +
                L"\nSize: " + std::to_wstring(stream.Size() / 1024) + L" KB";
            ImageInfoText().Text(info);
        }
        catch (...)
        {
            ImageInfoText().Text(L"Failed to load image preview");
        }
    }

    void MainWindow::LoadImageButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        // Open the file picker for supported ECG image formats.
        FileOpenPicker picker;
        
        auto hwnd = GetWindowFromWindowId(this->AppWindow().Id());
        auto initializeWithWindow = picker.as<IInitializeWithWindow>();
        initializeWithWindow->Initialize(hwnd);
        
        picker.ViewMode(PickerViewMode::Thumbnail);
        picker.SuggestedStartLocation(PickerLocationId::PicturesLibrary);
        picker.FileTypeFilter().Append(L".jpg");
        picker.FileTypeFilter().Append(L".jpeg");
        picker.FileTypeFilter().Append(L".png");
        picker.FileTypeFilter().Append(L".pdf");

        auto operation = picker.PickSingleFileAsync();
        operation.Completed([this](auto const& sender, auto const& status)
        {
            if (status == Windows::Foundation::AsyncStatus::Completed)
            {
                auto file = sender.GetResults();
                if (file)
                {
                    m_currentImagePath = file.Path().c_str();
                    
                    DispatcherQueue().TryEnqueue([this, file]()
                    {
                        UpdateStatus(L"Loaded: " + std::wstring(file.Name()));
                        AnalyzeButton().IsEnabled(true);
                        LoadImageAsync(m_currentImagePath);
                    });
                }
            }
        });
    }

    Windows::Foundation::IAsyncAction MainWindow::AnalyzeAsync()
    {
        co_await winrt::resume_background();

        // Run the analysis off the UI thread.
        m_currentResult = m_processor->AnalyzeECG(m_currentImagePath);

        co_await m_uiThread;

        if (m_currentResult.isValid)
        {
            m_hasResults = true;
            DisplayResults(m_currentResult);
            UpdateStatus(L"Analysis completed successfully");
            ExportCSVButton().IsEnabled(true);
            ExportJSONButton().IsEnabled(true);
        }
        else
        {
            UpdateStatus(L"Analysis failed: " + m_currentResult.errorMessage);
            Windows::UI::Popups::MessageDialog dialog(
                m_currentResult.errorMessage,
                L"Analysis Error");
            co_await dialog.ShowAsync();
        }

        AnalyzeButton().IsEnabled(true);
    }

    void MainWindow::AnalyzeButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_currentImagePath.empty())
        {
            UpdateStatus(L"Please load an ECG image first");
            return;
        }

        UpdateStatus(L"Analyzing ECG image...");
        AnalyzeButton().IsEnabled(false);
        AnalyzeAsync();
    }

    void MainWindow::DisplayResults(const ECGAnalysisResult& result)
    {
        // Display key metrics.
        std::wostringstream ss;
        ss << std::fixed << std::setprecision(1) << result.heartRate << L" bpm";
        HeartRateText().Text(ss.str());
        
        ss.str(L"");
        ss << std::fixed << std::setprecision(3) << result.avgRRInterval << L" s";
        AvgRRText().Text(ss.str());
        
        ss.str(L"");
        ss << std::fixed << std::setprecision(3) << result.minRRInterval << L" s";
        MinRRText().Text(ss.str());
        
        ss.str(L"");
        ss << std::fixed << std::setprecision(3) << result.maxRRInterval << L" s";
        MaxRRText().Text(ss.str());
        
        // Display features.
        Windows::Foundation::Collections::IVector<IInspectable> features = 
            winrt::single_threaded_observable_vector<IInspectable>();
        
        for (const auto& feature : result.features)
        {
            std::wostringstream timeStr, ampStr;
            timeStr << std::fixed << std::setprecision(3) << feature.time << L" s";
            ampStr << std::fixed << std::setprecision(2) << feature.amplitude << L" mV";
            
            features.Append(winrt::make<FeatureItem>(
                winrt::hstring(feature.type),
                winrt::hstring(timeStr.str()),
                winrt::hstring(ampStr.str())
            ));
        }
        
        FeaturesListView().ItemsSource(features);
        
        // Show results panel.
        ResultsPanel().Visibility(Visibility::Visible);
        NoResultsText().Visibility(Visibility::Collapsed);
    }

    void MainWindow::ClearResults()
    {
        ResultsPanel().Visibility(Visibility::Collapsed);
        NoResultsText().Visibility(Visibility::Visible);
        HeartRateText().Text(L"--");
        AvgRRText().Text(L"--");
        MinRRText().Text(L"--");
        MaxRRText().Text(L"--");
        FeaturesListView().ItemsSource(nullptr);
    }

    void MainWindow::ExportCSVButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_hasResults)
            return;

        FileSavePicker picker;
        
        auto hwnd = GetWindowFromWindowId(this->AppWindow().Id());
        auto initializeWithWindow = picker.as<IInitializeWithWindow>();
        initializeWithWindow->Initialize(hwnd);
        
        picker.SuggestedStartLocation(PickerLocationId::DocumentsLibrary);
        picker.FileTypeChoices().Insert(L"CSV File", single_threaded_vector<hstring>({ L".csv" }));
        picker.SuggestedFileName(L"ecg_analysis_results");

        auto operation = picker.PickSaveFileAsync();
        operation.Completed([this](auto const& sender, auto const& status)
        {
            if (status == Windows::Foundation::AsyncStatus::Completed)
            {
                auto file = sender.GetResults();
                if (file)
                {
                    std::wstring path = file.Path().c_str();
                    bool success = m_processor->ExportToCSV(m_currentResult, path);
                    
                    DispatcherQueue().TryEnqueue([this, success]()
                    {
                        if (success)
                            UpdateStatus(L"Results exported to CSV successfully");
                        else
                            UpdateStatus(L"Failed to export results to CSV");
                    });
                }
            }
        });
    }

    void MainWindow::ExportJSONButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        if (!m_hasResults)
            return;

        FileSavePicker picker;
        
        auto hwnd = GetWindowFromWindowId(this->AppWindow().Id());
        auto initializeWithWindow = picker.as<IInitializeWithWindow>();
        initializeWithWindow->Initialize(hwnd);
        
        picker.SuggestedStartLocation(PickerLocationId::DocumentsLibrary);
        picker.FileTypeChoices().Insert(L"JSON File", single_threaded_vector<hstring>({ L".json" }));
        picker.SuggestedFileName(L"ecg_analysis_results");

        auto operation = picker.PickSaveFileAsync();
        operation.Completed([this](auto const& sender, auto const& status)
        {
            if (status == Windows::Foundation::AsyncStatus::Completed)
            {
                auto file = sender.GetResults();
                if (file)
                {
                    std::wstring path = file.Path().c_str();
                    bool success = m_processor->ExportToJSON(m_currentResult, path);
                    
                    DispatcherQueue().TryEnqueue([this, success]()
                    {
                        if (success)
                            UpdateStatus(L"Results exported to JSON successfully");
                        else
                            UpdateStatus(L"Failed to export results to JSON");
                    });
                }
            }
        });
    }

    void MainWindow::ClearButton_Click(IInspectable const&, RoutedEventArgs const&)
    {
        m_currentImagePath.clear();
        m_hasResults = false;
        
        ECGImagePreview().Source(nullptr);
        ImageInfoText().Text(L"No image loaded");
        ClearResults();
        
        AnalyzeButton().IsEnabled(false);
        ExportCSVButton().IsEnabled(false);
        ExportJSONButton().IsEnabled(false);
        
        UpdateStatus(L"Ready to analyze ECG images");
    }
    
}
