#pragma once
#include "pch.h"
#include <vector>
#include <string>
#include <memory>
#include <functional>

namespace winrt::ECGAnalysisWin::implementation
{
    struct ECGPoint
    {
        // Time (seconds) and amplitude (mV) for a single waveform sample.
        double time;
        double amplitude;
    };

    struct ECGFeature
    {
        // Feature label and its position in time/amplitude.
        std::wstring type; // P, Q, R, S, T
        double time;
        double amplitude;
    };

    struct ECGAnalysisResult
    {
        // Aggregated outputs from the analysis pipeline.
        std::vector<ECGFeature> features;
        double heartRate;
        std::vector<double> rrIntervals;
        double avgRRInterval;
        double minRRInterval;
        double maxRRInterval;
        bool isValid;
        std::wstring errorMessage;
    };

    class ECGProcessor
    {
    public:
        ECGProcessor();
        ~ECGProcessor();

        // Image validation
        bool ValidateImage(const std::wstring& filePath);
        
        // Image preprocessing
        bool PreprocessImage(const std::wstring& filePath);
        
        // ECG analysis
        ECGAnalysisResult AnalyzeECG(const std::wstring& filePath);
        
        // Export results
        bool ExportToCSV(const ECGAnalysisResult& result, const std::wstring& outputPath);
        bool ExportToJSON(const ECGAnalysisResult& result, const std::wstring& outputPath);
        
        // Progress callback
        void SetProgressCallback(std::function<void(int)> callback);

    private:
        // Optional progress callback (0-100).
        std::function<void(int)> m_progressCallback;
        
        // Internal processing methods
        bool DetectGridlines(const std::vector<uint8_t>& imageData, int width, int height);
        std::vector<ECGPoint> ExtractWaveform(const std::vector<uint8_t>& imageData, int width, int height);
        std::vector<ECGFeature> DetectFeatures(const std::vector<ECGPoint>& waveform);
        double CalculateHeartRate(const std::vector<ECGFeature>& features);
        std::vector<double> CalculateRRIntervals(const std::vector<ECGFeature>& features);
        
        // Image enhancement
        void DenoiseImage(std::vector<uint8_t>& imageData, int width, int height);
        void AdjustContrast(std::vector<uint8_t>& imageData, int width, int height);
        void CorrectSkew(std::vector<uint8_t>& imageData, int& width, int& height);
        
        void UpdateProgress(int progress);
    };
}
