#include "model.hpp"

#include "utils.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <utility>

namespace moodmusic {
namespace {

constexpr const char* kModelHeader = "MOODMUSIC_BIN_v1";

std::vector<Mood> allMoods() {
  return {
      Mood::Neutral,
      Mood::Happy,
      Mood::Sad,
      Mood::Calm,
      Mood::Energetic,
      Mood::Tense,
      Mood::Dreamy,
  };
}

std::vector<std::string> parseCsvLine(const std::string& line) {
  std::vector<std::string> columns;
  std::string current;
  bool in_quotes = false;

  for (std::size_t i = 0; i < line.size(); ++i) {
    const char ch = line[i];
    if (ch == '"') {
      if (in_quotes && i + 1 < line.size() && line[i + 1] == '"') {
        current.push_back('"');
        ++i;
      } else {
        in_quotes = !in_quotes;
      }
      continue;
    }

    if (ch == ',' && !in_quotes) {
      columns.push_back(trim(current));
      current.clear();
    } else {
      current.push_back(ch);
    }
  }

  columns.push_back(trim(current));
  return columns;
}

std::vector<std::string> splitByPipe(const std::string& value) {
  std::vector<std::string> parts;
  std::string segment;
  std::istringstream stream(value);
  while (std::getline(stream, segment, '|')) {
    parts.push_back(segment);
  }
  return parts;
}

std::vector<std::vector<double>> buildTransitionTable(std::size_t states, Mood mood) {
  std::vector<std::vector<double>> table(states, std::vector<double>(states, 0.01));

  for (std::size_t i = 0; i < states; ++i) {
    table[i][i] += 0.4;

    if (i + 1 < states) {
      table[i][i + 1] += (mood == Mood::Happy || mood == Mood::Energetic) ? 0.7 : 0.35;
    }
    if (i >= 1) {
      table[i][i - 1] += (mood == Mood::Sad || mood == Mood::Calm || mood == Mood::Dreamy) ? 0.65 : 0.25;
    }
    if (i + 2 < states) {
      table[i][i + 2] += (mood == Mood::Energetic || mood == Mood::Tense) ? 0.5 : 0.2;
    }
    if (i >= 2) {
      table[i][i - 2] += (mood == Mood::Dreamy || mood == Mood::Sad) ? 0.45 : 0.12;
    }

    if (mood == Mood::Tense) {
      table[i][states - 1 - i] += 0.3;
    }
  }

  return table;
}

std::size_t chooseNextState(const std::vector<double>& probabilities, std::mt19937& rng) {
  std::discrete_distribution<std::size_t> distribution(probabilities.begin(), probabilities.end());
  return distribution(rng);
}

int clampInt(int value, int min_value, int max_value) {
  return std::max(min_value, std::min(value, max_value));
}

double clampDouble(double value, double min_value, double max_value) {
  return std::max(min_value, std::min(value, max_value));
}

}  // namespace

MoodMusicModel::MoodMusicModel() {
  initializeDefaults();
}

void MoodMusicModel::initializeDefaults() {
  keyword_weights_.clear();
  mood_song_map_.clear();

  keyword_weights_[Mood::Happy] = {
      {"happy", 2.2}, {"joy", 2.0},   {"joyful", 2.0}, {"great", 1.7}, {"smile", 1.5},
      {"fun", 1.4},   {"bright", 1.4}, {"sunny", 1.3},  {"excited", 1.6},
  };

  keyword_weights_[Mood::Sad] = {
      {"sad", 2.2},   {"down", 1.8},  {"cry", 1.9},    {"lonely", 1.7},
      {"gloom", 1.5}, {"broken", 1.7}, {"blue", 1.4},   {"hurt", 1.6},
  };

  keyword_weights_[Mood::Calm] = {
      {"calm", 2.2},     {"peace", 1.9},  {"relax", 1.8},  {"soft", 1.5},
      {"quiet", 1.5},    {"breathe", 1.4}, {"serene", 1.8}, {"gentle", 1.6},
  };

  keyword_weights_[Mood::Energetic] = {
      {"power", 2.2}, {"energy", 2.1}, {"run", 1.7},   {"hype", 1.8},
      {"boost", 1.5}, {"drive", 1.6},  {"wild", 1.6},  {"party", 1.8},
  };

  keyword_weights_[Mood::Tense] = {
      {"tense", 2.2},     {"stress", 2.0},   {"anxious", 2.1}, {"fear", 1.8},
      {"pressure", 1.9},  {"nervous", 1.8},  {"worry", 1.7},   {"uncertain", 1.6},
  };

  keyword_weights_[Mood::Dreamy] = {
      {"dream", 2.2},  {"float", 1.8}, {"night", 1.4}, {"space", 1.6},
      {"ethereal", 2.0}, {"mist", 1.5}, {"moon", 1.6},  {"ambient", 1.9},
  };

  keyword_weights_[Mood::Neutral] = {
      {"okay", 0.9}, {"fine", 0.8}, {"normal", 0.9}, {"average", 0.7},
  };

  mood_song_map_[Mood::Happy] = {
      {"Good as Hell", "Lizzo", "Pop", "High-energy feel-good anthem"},
      {"Best Day Of My Life", "American Authors", "Indie Pop", "Bright melody and optimistic tempo"},
      {"Walking on Sunshine", "Katrina and the Waves", "Classic Pop", "Upbeat rhythm for joyful moments"},
  };

  mood_song_map_[Mood::Sad] = {
      {"Someone Like You", "Adele", "Soul", "Reflective songwriting for low moments"},
      {"Fix You", "Coldplay", "Alternative", "Comforting and emotional progression"},
      {"Liability", "Lorde", "Indie Pop", "Soft and introspective texture"},
  };

  mood_song_map_[Mood::Calm] = {
      {"Weightless", "Marconi Union", "Ambient", "Scientifically calming ambient track"},
      {"Bloom", "ODESZA", "Electronic", "Gentle electronic layers"},
      {"River Flows in You", "Yiruma", "Piano", "Minimal and soothing piano flow"},
  };

  mood_song_map_[Mood::Energetic] = {
      {"Titanium", "David Guetta ft. Sia", "EDM", "Strong pulse and explosive energy"},
      {"Stronger", "Kanye West", "Hip-Hop", "Motivational beat-forward groove"},
      {"Can't Hold Us", "Macklemore & Ryan Lewis", "Rap", "Relentless momentum and drive"},
  };

  mood_song_map_[Mood::Tense] = {
      {"Time", "Hans Zimmer", "Score", "Cinematic build-up with controlled tension"},
      {"The Host of Seraphim", "Dead Can Dance", "Dark Ambient", "Suspended harmonics and emotional gravity"},
      {"Clubbed to Death", "Rob Dougan", "Electronica", "Persistent intensity and rhythmic pressure"},
  };

  mood_song_map_[Mood::Dreamy] = {
      {"Intro", "The xx", "Ambient Pop", "Minimal textures with floating mood"},
      {"A Moment Apart", "ODESZA", "Electronic", "Atmospheric and expansive soundscape"},
      {"Space Song", "Beach House", "Dream Pop", "Ethereal layers for reflective states"},
  };

  mood_song_map_[Mood::Neutral] = {
      {"Midnight City", "M83", "Synth Pop", "Balanced between mellow and upbeat"},
      {"Sunset Lover", "Petit Biscuit", "Electronic", "Neutral emotional baseline with gentle movement"},
      {"Holocene", "Bon Iver", "Indie Folk", "Steady and grounded listening"},
  };
}

bool MoodMusicModel::loadModel(const std::string& file_path) {
  std::ifstream input(file_path, std::ios::binary);
  if (!input.is_open()) {
    logWarning("Model file not found at '" + file_path + "'. Using default in-memory weights.");
    return false;
  }

  std::string header;
  if (!std::getline(input, header) || trim(header) != kModelHeader) {
    logWarning("Model file header mismatch for '" + file_path + "'. Using defaults.");
    return false;
  }

  std::map<Mood, WeightTable> loaded_weights;
  std::string line;

  while (std::getline(input, line)) {
    line = trim(line);
    if (line.empty()) {
      continue;
    }

    if (line.rfind("MOOD|", 0) != 0) {
      continue;
    }

    const auto parts = splitByPipe(line);
    if (parts.size() != 3) {
      continue;
    }

    const Mood mood = moodFromString(parts[1]);

    int count = 0;
    try {
      count = std::max(0, std::stoi(parts[2]));
    } catch (const std::exception&) {
      continue;
    }

    WeightTable table;
    for (int i = 0; i < count; ++i) {
      std::string row;
      if (!std::getline(input, row)) {
        break;
      }

      const auto weight_parts = splitByPipe(trim(row));
      if (weight_parts.size() != 2) {
        continue;
      }

      try {
        table[toLower(weight_parts[0])] = std::stod(weight_parts[1]);
      } catch (const std::exception&) {
        continue;
      }
    }

    if (!table.empty()) {
      loaded_weights[mood] = std::move(table);
    }
  }

  if (loaded_weights.empty()) {
    logWarning("No valid weights loaded from model file. Keeping defaults.");
    return false;
  }

  keyword_weights_ = std::move(loaded_weights);
  logInfo("Model loaded from '" + file_path + "'.");
  return true;
}

bool MoodMusicModel::saveModel(const std::string& file_path) const {
  std::ofstream output(file_path, std::ios::binary | std::ios::trunc);
  if (!output.is_open()) {
    logError("Unable to save model to '" + file_path + "'.");
    return false;
  }

  output << kModelHeader << '\n';

  for (const Mood mood : allMoods()) {
    const auto table_it = keyword_weights_.find(mood);
    if (table_it == keyword_weights_.end()) {
      continue;
    }

    output << "MOOD|" << moodToString(mood) << "|" << table_it->second.size() << '\n';
    for (const auto& [keyword, weight] : table_it->second) {
      output << keyword << '|' << weight << '\n';
    }
  }

  logInfo("Model persisted at '" + file_path + "'.");
  return true;
}

bool MoodMusicModel::trainFromCsv(const std::string& csv_path) {
  std::ifstream input(csv_path);
  if (!input.is_open()) {
    logError("Unable to open dataset file '" + csv_path + "'.");
    return false;
  }

  std::size_t trained_rows = 0;
  std::string line;

  while (std::getline(input, line)) {
    const std::string clean_line = trim(line);
    if (clean_line.empty()) {
      continue;
    }

    if (trained_rows == 0 && toLower(clean_line).find("text,mood") != std::string::npos) {
      continue;
    }

    const auto columns = parseCsvLine(clean_line);
    if (columns.size() < 2) {
      continue;
    }

    const std::string text = columns[0];
    const Mood mood = moodFromString(columns[1]);

    const auto tokens = tokenize(text);
    if (tokens.empty()) {
      continue;
    }

    for (const auto& token : tokens) {
      auto& weight = keyword_weights_[mood][token];
      weight += 0.085;
      if (weight > 4.0) {
        weight = 4.0;
      }
    }

    ++trained_rows;
  }

  if (trained_rows == 0) {
    logWarning("No training rows consumed from dataset '" + csv_path + "'.");
    return false;
  }

  logInfo("Training complete. Rows processed: " + std::to_string(trained_rows));
  return true;
}

Mood MoodMusicModel::predictMood(const std::string& text) const {
  const auto tokens = tokenize(text);
  if (tokens.empty()) {
    return Mood::Neutral;
  }

  std::map<Mood, double> scores;
  for (const Mood mood : allMoods()) {
    scores[mood] = 0.05;
  }

  for (const auto& token : tokens) {
    for (const auto& [mood, table] : keyword_weights_) {
      const auto it = table.find(token);
      if (it != table.end()) {
        scores[mood] += it->second;
      }
    }
  }

  const std::string lowered_text = toLower(text);
  if (lowered_text.find("!") != std::string::npos) {
    scores[Mood::Happy] += 0.4;
    scores[Mood::Energetic] += 0.45;
  }
  if (lowered_text.find("tired") != std::string::npos || lowered_text.find("exhaust") != std::string::npos) {
    scores[Mood::Calm] += 0.35;
    scores[Mood::Sad] += 0.2;
  }
  if (lowered_text.find("focus") != std::string::npos || lowered_text.find("study") != std::string::npos) {
    scores[Mood::Calm] += 0.4;
    scores[Mood::Neutral] += 0.3;
  }

  Mood best_mood = Mood::Neutral;
  double best_score = -std::numeric_limits<double>::infinity();
  double second_score = -std::numeric_limits<double>::infinity();

  for (const auto& [mood, score] : scores) {
    if (score > best_score) {
      second_score = best_score;
      best_score = score;
      best_mood = mood;
    } else if (score > second_score) {
      second_score = score;
    }
  }

  if (best_score < 0.75 || (best_score - second_score) < 0.15) {
    return Mood::Neutral;
  }

  return best_mood;
}

std::vector<SongRecommendation> MoodMusicModel::recommendSongs(Mood mood, std::size_t max_songs) const {
  const auto it = mood_song_map_.find(mood);
  if (it == mood_song_map_.end()) {
    return {};
  }

  std::vector<SongRecommendation> output;
  const auto capped = std::min(max_songs, it->second.size());
  output.reserve(capped);

  for (std::size_t i = 0; i < capped; ++i) {
    output.push_back(it->second[i]);
  }

  return output;
}

MidiArrangement MoodMusicModel::generateArrangement(Mood mood,
                                                    PlaybackMode mode,
                                                    double intensity) const {
  struct Profile {
    int base_tempo;
    std::string scale;
    std::string instrument;
    std::vector<int> notes;
  };

  const std::map<Mood, Profile> profiles = {
      {Mood::Neutral, {100, "C Major", "Piano", {60, 62, 64, 65, 67, 69, 71}}},
      {Mood::Happy, {122, "C Major", "Piano", {60, 62, 64, 67, 69, 72, 74}}},
      {Mood::Sad, {76, "A Minor", "Cello", {57, 59, 60, 64, 65, 69, 72}}},
      {Mood::Calm, {88, "D Major", "Warm Pad", {62, 64, 66, 69, 71, 73, 76}}},
      {Mood::Energetic, {138, "E Minor Pentatonic", "Synth Lead", {64, 67, 69, 71, 74, 76, 79}}},
      {Mood::Tense, {112, "D Modal", "Strings", {62, 63, 65, 68, 69, 71, 74}}},
      {Mood::Dreamy, {82, "Whole Tone", "Airy Pad", {60, 62, 64, 66, 68, 70, 72}}},
  };

  const auto profile_it = profiles.find(mood);
  const Profile profile = (profile_it != profiles.end()) ? profile_it->second : profiles.at(Mood::Neutral);

  const double bounded_intensity = clampDouble(intensity, 0.0, 1.0);
  int tempo = profile.base_tempo;

  switch (mode) {
    case PlaybackMode::Studio:
      tempo -= 3;
      break;
    case PlaybackMode::Live:
      tempo += 7;
      break;
    case PlaybackMode::Adaptive:
      tempo += static_cast<int>((bounded_intensity - 0.5) * 26.0);
      break;
    case PlaybackMode::Generative:
      tempo += static_cast<int>(bounded_intensity * 12.0);
      break;
    default:
      break;
  }

  MidiArrangement arrangement;
  arrangement.mode = mode;
  arrangement.scale = profile.scale;
  arrangement.instrument = profile.instrument;
  arrangement.tempo_bpm = clampInt(tempo, 60, 180);

  const auto transition_table = buildTransitionTable(profile.notes.size(), mood);

  const auto seed = static_cast<unsigned int>(
      std::chrono::high_resolution_clock::now().time_since_epoch().count() +
      static_cast<long long>(static_cast<int>(mood) * 101) +
      static_cast<long long>(static_cast<int>(mode) * 307));

  std::mt19937 rng(seed);
  std::uniform_int_distribution<int> velocity_noise(-10, 10);
  std::uniform_real_distribution<double> probability(0.0, 1.0);

  const int beat_ms = static_cast<int>(60000.0 / static_cast<double>(arrangement.tempo_bpm));
  std::size_t state = profile.notes.size() / 2;

  arrangement.events.reserve(96);

  for (int step = 0; step < 32; ++step) {
    state = chooseNextState(transition_table[state], rng);

    const int base_note = profile.notes[state];
    const int octave_lift = (mode == PlaybackMode::Generative && step % 8 == 0) ? 12 : 0;
    const int note = clampInt(base_note + octave_lift, 36, 96);

    int velocity = 68 + static_cast<int>(bounded_intensity * 24.0);
    velocity += static_cast<int>(std::sin(static_cast<double>(step) * 0.5) * 11.0);
    velocity += velocity_noise(rng);

    if (mode == PlaybackMode::Live) {
      velocity += 6;
    } else if (mode == PlaybackMode::Studio) {
      velocity -= 4;
    }

    velocity = clampInt(velocity, 38, 127);

    int duration = beat_ms;
    if (mood == Mood::Calm || mood == Mood::Dreamy) {
      duration = static_cast<int>(beat_ms * 1.45);
    } else if (mood == Mood::Energetic) {
      duration = static_cast<int>(beat_ms * ((step % 2 == 0) ? 0.6 : 0.8));
    }

    if (mode == PlaybackMode::Generative && probability(rng) < 0.22) {
      duration = static_cast<int>(duration * 0.8);
    }

    duration = std::max(duration, 90);

    arrangement.events.push_back({0, 0x90, note, velocity});

    if (mode == PlaybackMode::Generative && probability(rng) < 0.2) {
      const int harmony_note = clampInt(note + ((probability(rng) < 0.5) ? 4 : 7), 36, 100);
      arrangement.events.push_back({0, 0x90, harmony_note, clampInt(velocity - 18, 28, 110)});
      arrangement.events.push_back({duration, 0x80, harmony_note, 0});
      arrangement.events.push_back({0, 0x80, note, 0});
    } else {
      arrangement.events.push_back({duration, 0x80, note, 0});
    }

    if (mode == PlaybackMode::Live && probability(rng) < 0.14) {
      arrangement.events.push_back({0, 0xB0, 1, clampInt(static_cast<int>(probability(rng) * 127.0), 0, 127)});
    }
  }

  return arrangement;
}

std::string MoodMusicModel::moodToString(Mood mood) {
  switch (mood) {
    case Mood::Happy:
      return "Happy";
    case Mood::Sad:
      return "Sad";
    case Mood::Calm:
      return "Calm";
    case Mood::Energetic:
      return "Energetic";
    case Mood::Tense:
      return "Tense";
    case Mood::Dreamy:
      return "Dreamy";
    case Mood::Neutral:
    default:
      return "Neutral";
  }
}

Mood MoodMusicModel::moodFromString(const std::string& mood_text) {
  const std::string normalized = toLower(trim(mood_text));

  if (normalized == "happy" || normalized == "joyful") {
    return Mood::Happy;
  }
  if (normalized == "sad" || normalized == "melancholy") {
    return Mood::Sad;
  }
  if (normalized == "calm" || normalized == "relaxed") {
    return Mood::Calm;
  }
  if (normalized == "energetic" || normalized == "powerful" || normalized == "hyped") {
    return Mood::Energetic;
  }
  if (normalized == "tense" || normalized == "anxious") {
    return Mood::Tense;
  }
  if (normalized == "dreamy" || normalized == "ethereal") {
    return Mood::Dreamy;
  }

  return Mood::Neutral;
}

}  // namespace moodmusic


