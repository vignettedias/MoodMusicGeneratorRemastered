#pragma once

#include "model.hpp"

#include <mutex>
#include <string>
#include <vector>

namespace moodmusic {

enum class LogLevel {
  Debug = 0,
  Info,
  Warning,
  Error
};

class Logger {
 public:
  static Logger& instance();

  void setLevel(LogLevel level);
  void setLogFile(const std::string& file_path);
  void log(LogLevel level, const std::string& message);

 private:
  Logger() = default;

  std::mutex mutex_;
  LogLevel level_ {LogLevel::Info};
  std::string file_path_;
};

void logDebug(const std::string& message);
void logInfo(const std::string& message);
void logWarning(const std::string& message);
void logError(const std::string& message);

std::string toLower(std::string input);
std::string trim(const std::string& input);
std::vector<std::string> tokenize(const std::string& text);
bool fileExists(const std::string& path);

PlaybackMode playbackModeFromString(const std::string& raw_mode);
std::string playbackModeToString(PlaybackMode mode);

bool rtMidiAvailable();
bool playArrangementWithRtMidi(const MidiArrangement& arrangement, std::string& error);

}  // namespace moodmusic

