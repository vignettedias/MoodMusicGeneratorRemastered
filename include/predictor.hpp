#pragma once

#include "model.hpp"

#include <memory>
#include <string>
#include <vector>

namespace moodmusic {

struct PredictionResult {
  std::string input_text;
  Mood mood {Mood::Neutral};
  PlaybackMode playback_mode {PlaybackMode::Adaptive};
  double confidence {0.0};
  std::vector<SongRecommendation> songs;
  MidiArrangement arrangement;
};

class MoodPredictor {
 public:
  explicit MoodPredictor(std::shared_ptr<MoodMusicModel> model);

  PredictionResult predict(const std::string& text,
                           PlaybackMode mode = PlaybackMode::Adaptive) const;

  bool train(const std::string& dataset_path, const std::string& output_model_path);

 private:
  std::shared_ptr<MoodMusicModel> model_;

  double estimateConfidence(const std::string& text, Mood mood) const;
};

}  // namespace moodmusic

