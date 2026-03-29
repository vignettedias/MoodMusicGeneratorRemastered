#include "model.hpp"
#include "predictor.hpp"
#include "utils.hpp"

#include <nlohmann/json.hpp>

#include <iostream>
#include <memory>
#include <string>

namespace moodmusic::api {
int runServer(const std::string& model_path, const std::string& host, int port);
}

namespace {

void printUsage() {
  std::cout
      << "AI-Based Mood Music Generator (C++ Version)\n\n"
      << "Usage:\n"
      << "  mood_music_app --server [--host 0.0.0.0] [--port 8080] [--model models/trained_model.bin]\n"
      << "  mood_music_app --text \"I feel happy\" [--mode adaptive] [--play-live]\n"
      << "  mood_music_app --train [--dataset data/sample_dataset.csv] [--model models/trained_model.bin]\n"
      << "  mood_music_app --help\n\n"
      << "Playback modes: studio, live, adaptive, generative\n";
}

nlohmann::json predictionToCliJson(const moodmusic::PredictionResult& result) {
  nlohmann::json output;
  output["text"] = result.input_text;
  output["mood"] = moodmusic::MoodMusicModel::moodToString(result.mood);
  output["confidence"] = result.confidence;
  output["mode"] = moodmusic::playbackModeToString(result.playback_mode);

  nlohmann::json songs = nlohmann::json::array();
  for (const auto& song : result.songs) {
    songs.push_back(song.title + " - " + song.artist);
  }

  output["songs"] = std::move(songs);
  output["arrangement"] = {
      {"tempo_bpm", result.arrangement.tempo_bpm},
      {"scale", result.arrangement.scale},
      {"instrument", result.arrangement.instrument},
      {"midi_event_count", result.arrangement.events.size()},
  };

  return output;
}

}  // namespace

int main(int argc, char* argv[]) {
  moodmusic::Logger::instance().setLevel(moodmusic::LogLevel::Info);
  moodmusic::Logger::instance().setLogFile("mood_music.log");

  bool run_server = (argc == 1);
  bool train_model = false;
  bool play_live = false;

  std::string text;
  std::string host = "0.0.0.0";
  int port = 8080;
  std::string model_path = "models/trained_model.bin";
  std::string dataset_path = "data/sample_dataset.csv";
  moodmusic::PlaybackMode mode = moodmusic::PlaybackMode::Adaptive;

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];

    if (arg == "--help") {
      printUsage();
      return 0;
    }

    if (arg == "--server") {
      run_server = true;
      continue;
    }

    if (arg == "--train") {
      train_model = true;
      continue;
    }

    if (arg == "--play-live") {
      play_live = true;
      continue;
    }

    if (arg == "--text" && i + 1 < argc) {
      text = argv[++i];
      continue;
    }

    if (arg == "--host" && i + 1 < argc) {
      host = argv[++i];
      continue;
    }

    if (arg == "--port" && i + 1 < argc) {
      port = std::stoi(argv[++i]);
      continue;
    }

    if (arg == "--model" && i + 1 < argc) {
      model_path = argv[++i];
      continue;
    }

    if (arg == "--dataset" && i + 1 < argc) {
      dataset_path = argv[++i];
      continue;
    }

    if (arg == "--mode" && i + 1 < argc) {
      mode = moodmusic::playbackModeFromString(argv[++i]);
      continue;
    }

    std::cerr << "Unknown argument: " << arg << "\n";
    printUsage();
    return 1;
  }

  auto model = std::make_shared<moodmusic::MoodMusicModel>();
  model->loadModel(model_path);
  moodmusic::MoodPredictor predictor(model);

  if (train_model) {
    if (!predictor.train(dataset_path, model_path)) {
      std::cerr << "Training failed. Check dataset path and file format.\n";
      return 1;
    }

    std::cout << "Model training completed and saved at " << model_path << "\n";
    if (text.empty() && !run_server) {
      return 0;
    }
  }

  if (!text.empty()) {
    const auto result = predictor.predict(text, mode);
    std::cout << predictionToCliJson(result).dump(2) << '\n';

    if (play_live) {
      std::string midi_error;
      const bool played = moodmusic::playArrangementWithRtMidi(result.arrangement, midi_error);
      if (!played) {
        std::cerr << "Live playback unavailable: " << midi_error << '\n';
      } else {
        std::cout << "MIDI stream played through RtMidi output port 0.\n";
      }
    }

    if (!run_server) {
      return 0;
    }
  }

  return moodmusic::api::runServer(model_path, host, port);
}

