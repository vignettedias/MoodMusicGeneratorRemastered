#include "predictor.hpp"

#include "utils.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>

namespace moodmusic {

MoodPredictor::MoodPredictor(std::shared_ptr<MoodMusicModel> model)
    : model_(std::move(model)) {
  if (!model_) {
    throw std::invalid_argument("MoodPredictor requires a non-null MoodMusicModel instance");
  }
}

PredictionResult MoodPredictor::predict(const std::string& text, PlaybackMode mode) const {
  PredictionResult result;
  result.input_text = text;
  result.playback_mode = mode;

  result.mood = model_->predictMood(text);
  result.confidence = estimateConfidence(text, result.mood);
  result.songs = model_->recommendSongs(result.mood, 3);

  const auto tokens = tokenize(text);
  double intensity = std::clamp(static_cast<double>(tokens.size()) / 14.0, 0.25, 1.0);

  if (result.mood == Mood::Energetic || result.mood == Mood::Tense) {
    intensity = std::min(1.0, intensity + 0.18);
  } else if (result.mood == Mood::Calm || result.mood == Mood::Dreamy) {
    intensity = std::max(0.2, intensity - 0.1);
  }

  result.arrangement = model_->generateArrangement(result.mood, mode, intensity);
  return result;
}

bool MoodPredictor::train(const std::string& dataset_path, const std::string& output_model_path) {
  if (!model_->trainFromCsv(dataset_path)) {
    return false;
  }

  return model_->saveModel(output_model_path);
}

double MoodPredictor::estimateConfidence(const std::string& text, Mood mood) const {
  const auto tokens = tokenize(text);
  if (tokens.empty()) {
    return 0.0;
  }

  static const std::map<Mood, std::set<std::string>> anchors = {
      {Mood::Happy, {"happy", "joy", "joyful", "excited", "smile", "great", "fun"}},
      {Mood::Sad, {"sad", "lonely", "cry", "broken", "down", "hurt", "blue"}},
      {Mood::Calm, {"calm", "peace", "quiet", "relax", "serene", "gentle", "soft"}},
      {Mood::Energetic, {"energy", "power", "hype", "run", "boost", "party", "drive"}},
      {Mood::Tense, {"tense", "stress", "anxious", "worry", "pressure", "fear"}},
      {Mood::Dreamy, {"dream", "ethereal", "night", "space", "ambient", "float"}},
      {Mood::Neutral, {"okay", "fine", "normal", "average"}},
  };

  std::size_t hits = 0;
  const auto anchor_it = anchors.find(mood);

  if (anchor_it != anchors.end()) {
    for (const auto& token : tokens) {
      if (anchor_it->second.find(token) != anchor_it->second.end()) {
        ++hits;
      }
    }
  }

  const double lexical_score = std::min(0.56, static_cast<double>(hits) * 0.16);
  const double length_score = std::min(0.22, static_cast<double>(tokens.size()) * 0.02);
  const double mood_bias = (mood == Mood::Neutral) ? 0.16 : 0.26;

  return std::clamp(lexical_score + length_score + mood_bias, 0.05, 0.99);
}

}  // namespace moodmusic

