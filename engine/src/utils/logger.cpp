#include "singularity/utils/logger.h"

#include <SDL3/SDL.h>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace Singularity
{
    namespace Utils
    {
        LoggerSetupInfo Logger::m_setupInfo;
        std::ofstream Logger::m_logFile;
        std::mutex Logger::m_mutex;
        std::vector<LogEntry> Logger::m_entries;
        std::uint64_t Logger::m_entriesVersion = 0;

        void Logger::Setup(LoggerSetupInfo setupInfo)
        {
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_setupInfo = std::move(setupInfo);

                if (m_logFile.is_open())
                    m_logFile.close();

                if (m_setupInfo.useFileWrite)
                {
                    std::string fileName = m_setupInfo.applicationName + ".log";
                    m_logFile.open(fileName, std::ios::out | std::ios::app);

                    if (!m_logFile.is_open())
                        std::cerr << "[Logger] Failed to open log file: " << fileName.c_str() << std::endl;
                }
            }

            LogInfo("Logger", "Logger successfully initialized!");
        }

        void Logger::LogInfo(const std::string& sender, const std::string& message)
        {
            WriteLog("INFO", sender, message, SDL_MESSAGEBOX_INFORMATION, false);
        }

        void Logger::LogWarning(const std::string& sender, const std::string& message)
        {
            WriteLog("WARNING", sender, message, SDL_MESSAGEBOX_WARNING, true);
        }

        void Logger::LogError(const std::string& sender, const std::string& message, LoggerErrorType type)
        {
            std::string level = (type == LoggerErrorType::Critical) ? "CRITICAL ERROR" : "ERROR";
            WriteLog(level, sender, message, SDL_MESSAGEBOX_ERROR, true);

            if (type == LoggerErrorType::Critical && !m_setupInfo.useMessageBoxes)
            {
                std::string title = m_setupInfo.applicationName + " - Critical Error";
                std::string body = "[" + sender + "]\n" + message;
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), body.c_str(), nullptr);
            }
        }

        void Logger::ClearEntries()
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_entries.clear();
            ++m_entriesVersion;
        }

        std::vector<LogEntry> Logger::GetEntrySnapshot()
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            return m_entries;
        }

        std::uint64_t Logger::GetEntryVersion()
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            return m_entriesVersion;
        }

        void Logger::WriteLog(const std::string& level, const std::string& sender, const std::string& message, uint32_t sdlBoxFlag, bool allowMessageBox)
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            const std::string timestamp = GetCurrentTimestamp();
            std::string formattedMessage = "[" + timestamp + "] [" + level + "] [" + sender + "]: " + message;
            m_entries.push_back(LogEntry{ timestamp, level, sender, message });
            ++m_entriesVersion;

            if (m_setupInfo.useConsoleWrite)
                std::cout << formattedMessage << std::endl;

            if (m_setupInfo.useFileWrite && m_logFile.is_open())
            {
                m_logFile << formattedMessage << std::endl;
                m_logFile.flush();
            }

            if (m_setupInfo.useMessageBoxes && allowMessageBox)
            {
                std::string title = m_setupInfo.applicationName + " - " + level;
                std::string body = sender + "\n" + message;
                ShowMessageBox(title, body, sdlBoxFlag);
            }
        }

        std::string Logger::GetCurrentTimestamp()
        {
            auto now = std::chrono::system_clock::now();
            auto in_time_t = std::chrono::system_clock::to_time_t(now);

            std::tm buf{};
#ifdef _WIN32
            localtime_s(&buf, &in_time_t);
#else
            localtime_r(&in_time_t, &buf);
#endif

            std::ostringstream ss;
            ss << std::put_time(&buf, "%Y-%m-%d %H:%M:%S");
            return ss.str();
        }

        void Logger::ShowMessageBox(const std::string &title, const std::string &message, const uint32_t boxFlag)
        {
            SDL_ShowSimpleMessageBox(boxFlag, title.c_str(), message.c_str(), nullptr);
        }
    }
}