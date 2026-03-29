#include "utils.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

#if defined(MOODMUSIC_HAS_RTMIDI) && __has_include(<RtMidi.h>)
#include <RtMidi.h>
#define MOODMUSIC_RTMIDI_HEADER_OK 1
#elif defined(MOODMUSIC_HAS_RTMIDI) && __has_include(<rtmidi/RtMidi.h>)
#include <rtmidi/RtMidi.h>
#define MOODMUSIC_RTMIDI_HEADER_OK 1
#else
#define MOODMUSIC_RTMIDI_HEADER_OK 0
#endif

namespace moodmusic {
namespace {

std::string nowTimestamp() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t current_time = std::chrono::system_clock::to_time_t(now);

  std::tm local_time {};
#if defined(_WIN32)
  localtime_s(&local_time, &current_time);
#else
  localtime_r(&current_time, &local_time);
#endif

  std::ostringstream builder;
  builder << std::put_time(&local_time, "%Y-%m-%d %H:%M:%S");
  return builder.str();
}

std::string levelToString(LogLevel level) {
  switch (level) {
    case LogLevel::Debug:
      return "DEBUG";
    case LogLevel::Info:
      return "INFO";
    case LogLevel::Warning:
      return "WARN";
    case LogLevel::Error:
      return "ERROR";
    default:
      return "INFO";
  }
}

bool shouldLog(LogLevel current_level, LogLevel requested_level) {
  return static_cast<int>(requested_level) >= static_cast<int>(current_level);
}

}  // namespace

Logger& Logger::instance() {
  static Logger logger;
  return logger;
}

void Logger::setLevel(LogLevel level) {
  std::lock_guard<std::mutex> lock(mutex_);
  level_ = level;
}

void Logger::setLogFile(const std::string& file_path) {
  std::lock_guard<std::mutex> lock(mutex_);
  file_path_ = file_path;
}

void Logger::log(LogLevel level, const std::string& message) {
  std::lock_guard<std::mutex> lock(mutex_);

  if (!shouldLog(level_, level)) {
    return;
  }

  const std::string final_message = "[" + nowTimestamp() + "] [" + levelToString(level) + "] " + message;

  if (level == LogLevel::Error || level == LogLevel::Warning) {
    std::cerr << final_message << std::endl;
  } else {
    std::cout << final_message << std::endl;
  }

  if (!file_path_.empty()) {
    std::ofstream output(file_path_, std::ios::app);
    if (output.is_open()) {
      output << final_message << '\n';
    }
  }
}

void logDebug(const std::string& message) {
  Logger::instance().log(LogLevel::Debug, message);
}

void logInfo(const std::string& message) {
  Logger::instance().log(LogLevel::Info, message);
}

void logWarning(const std::string& message) {
  Logger::instance().log(LogLevel::Warning, message);
}

void logError(const std::string& message) {
  Logger::instance().log(LogLevel::Error, message);
}

std::string toLower(std::string input) {
  std::transform(input.begin(), input.end(), input.begin(), [](unsigned char ch) {
    return static_cast<char>(std::tolower(ch));
  });
  return input;
}

std::string trim(const std::string& input) {
  if (input.empty()) {
    return {};
  }

  std::size_t begin = 0;
  while (begin < input.size() && std::isspace(static_cast<unsigned char>(input[begin])) != 0) {
    ++begin;
  }

  if (begin == input.size()) {
    return {};
  }

  std::size_t end = input.size() - 1;
  while (end > begin && std::isspace(static_cast<unsigned char>(input[end])) != 0) {
    --end;
  }

  return input.substr(begin, end - begin + 1);
}

std::vector<std::string> tokenize(const std::string& text) {
  std::vector<std::string> tokens;
  std::string current;

  for (char raw_ch : text) {
    const unsigned char ch = static_cast<unsigned char>(raw_ch);

    if (std::isalnum(ch) != 0 || raw_ch == '\'') {
      current.push_back(static_cast<char>(std::tolower(ch)));
      continue;
    }

    if (!current.empty()) {
      tokens.push_back(current);
      current.clear();
    }
  }

  if (!current.empty()) {
    tokens.push_back(current);
  }

  return tokens;
}

bool fileExists(const std::string& path) {
  std::ifstream input(path);
  return input.good();
}

PlaybackMode playbackModeFromString(const std::string& raw_mode) {
  const std::string normalized = toLower(trim(raw_mode));

  if (normalized == "studio") {
    return PlaybackMode::Studio;
  }
  if (normalized == "live") {
    return PlaybackMode::Live;
  }
  if (normalized == "generative") {
    return PlaybackMode::Generative;
  }

  return PlaybackMode::Adaptive;
}

std::string playbackModeToString(PlaybackMode mode) {
  switch (mode) {
    case PlaybackMode::Studio:
      return "studio";
    case PlaybackMode::Live:
      return "live";
    case PlaybackMode::Generative:
      return "generative";
    case PlaybackMode::Adaptive:
    default:
      return "adaptive";
  }
}

bool rtMidiAvailable() {
  return MOODMUSIC_RTMIDI_HEADER_OK == 1;
}

bool playArrangementWithRtMidi(const MidiArrangement& arrangement, std::string& error) {
#if MOODMUSIC_RTMIDI_HEADER_OK == 1
  try {
    RtMidiOut midi_out;

    if (midi_out.getPortCount() == 0) {
      error = "RtMidi is enabled but no output MIDI port was found.";
      return false;
    }

    midi_out.openPort(0);

    std::vector<unsigned char> message(3);
    for (const auto& event : arrangement.events) {
      if (event.delta_ms > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(event.delta_ms));
      }

      message[0] = static_cast<unsigned char>(event.status & 0xFF);
      message[1] = static_cast<unsigned char>(event.data1 & 0x7F);
      message[2] = static_cast<unsigned char>(event.data2 & 0x7F);
      midi_out.sendMessage(&message);
    }

    return true;
  } catch (const RtMidiError& ex) {
    error = ex.getMessage();
    return false;
  } catch (const std::exception& ex) {
    error = ex.what();
    return false;
  }
#else
  (void)arrangement;
  error = "RtMidi playback is not available in this build.";
  return false;
#endif
}

}  // namespace moodmusic

