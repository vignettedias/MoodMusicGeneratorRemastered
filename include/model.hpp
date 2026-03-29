#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace moodmusic {

enum class Mood {
  Neutral = 0,
  Happy,
  Sad,
  Calm,
  Energetic,
  Tense,
  Dreamy
};

enum class PlaybackMode {
  Studio = 0,
  Live,
  Adaptive,
  Generative
};

struct SongRecommendation {
  std::string title;
  std::string artist;
  std::string genre;
  std::string reason;
};

struct MidiEvent {
  int delta_ms {0};
  int status {0x90};
  int data1 {60};
  int data2 {80};
};

struct MidiArrangement {
  int tempo_bpm {100};
  std::string scale {"C Major"};
  std::string instrument {"Piano"};
  PlaybackMode mode {PlaybackMode::Adaptive};
  std::vector<MidiEvent> events;
};

class MoodMusicModel {
 public:
  MoodMusicModel();

  bool loadModel(const std::string& file_path);
  bool saveModel(const std::string& file_path) const;
  bool trainFromCsv(const std::string& csv_path);

  Mood predictMood(const std::string& text) const;
  std::vector<SongRecommendation> recommendSongs(Mood mood, std::size_t max_songs = 3) const;
  MidiArrangement generateArrangement(Mood mood, PlaybackMode mode, double intensity = 0.5) const;

  static std::string moodToString(Mood mood);
  static Mood moodFromString(const std::string& mood_text);

 private:
  using WeightTable = std::map<std::string, double>;
  std::map<Mood, WeightTable> keyword_weights_;
  std::map<Mood, std::vector<SongRecommendation>> mood_song_map_;

  void initializeDefaults();
};

}  // namespace moodmusic

