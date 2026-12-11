#pragma once

#include <singularitylib_export.h>

#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace Singularity
{
    namespace Utils
    {
        struct SINGULARITY_EXPORT LoggerSetupInfo
        {
            std::string applicationName = "Singularity";
            bool useConsoleWrite = true;
            bool useFileWrite = true;
            bool useMessageBoxes = false;
        };

        enum class LoggerErrorType
        {
            NonCritical,
            Critical
        };

        struct LogEntry
        {
            std::string timestamp;
            std::string level;
            std::string sender;
            std::string message;
        };

        class SINGULARITY_EXPORT Logger
        {
        public:
            static void Setup(LoggerSetupInfo setupInfo);

            static void LogInfo(const std::string& sender, const std::string& message);
            static void LogWarning(const std::string& sender, const std::string& message);
            static void LogError(const std::string& sender, const std::string& message, LoggerErrorType type);

            static std::vector<LogEntry>* GetEntries() { return &m_entries; };
            static std::vector<LogEntry> GetEntrySnapshot();
            static std::uint64_t GetEntryVersion();
            static void ClearEntries();
        private:
            static void WriteLog(const std::string& level, const std::string& sender, const std::string& message, uint32_t sdlBoxFlag, bool allowMessageBox);
            static std::string GetCurrentTimestamp();
            static void ShowMessageBox(const std::string &title, const std::string &message, const uint32_t boxFlag);

            static LoggerSetupInfo m_setupInfo;
            static std::ofstream m_logFile;
            static std::mutex m_mutex;
            static std::vector<LogEntry> m_entries;
            static std::uint64_t m_entriesVersion;
        };
    }
}