# AI-Based Mood Music Generator (C++ Version)

A production-ready C++17 project that detects user mood from text, maps it to music recommendations, generates dynamic MIDI arrangements, and exposes everything over a REST API with a simple web UI.

**Authors:** Done by Vighnesh Das with Swayam and Ammar

## 🚀 Features

- Mood detection from text using a lightweight keyword-weight classifier
- Mood-to-Music recommendation engine with explainable rationale
- Dynamic MIDI arrangement generation with Markov-style note transitions
- Multiple generation modes: `studio`, `live`, `adaptive`, `generative`
- Optional real-time MIDI output via RtMidi
- Local HTTP API (`POST /predict`) using `cpp-httplib`
- JSON request/response handling with `nlohmann/json`
- Frontend dashboard for interactive predictions
- GoogleTest coverage for predictor and API contract
- Dockerized deployment path

## 🧠 Architecture

The codebase is organized in clean modular layers:

- **Domain / Model Layer**
  - `include/model.hpp`, `src/model.cpp`
  - Handles mood model weights, training, prediction, recommendation mapping, and MIDI arrangement generation.

- **Application Layer**
  - `include/predictor.hpp`, `src/predictor.cpp`
  - Coordinates model inference and computes confidence + generation intensity.

- **Infrastructure / Utility Layer**
  - `include/utils.hpp`, `src/utils.cpp`
  - Logging, text normalization/tokenization, mode parsing, optional RtMidi playback.

- **Transport / API Layer**
  - `api/server.cpp`, `api/routes.cpp`
  - REST endpoints, request validation, response shaping, health checks, frontend static hosting.

- **Interface Layer**
  - `frontend/`
  - Browser UI to call `/predict` and render mood + songs.

## ⚙️ Setup Instructions

### Prerequisites

- C++17-compatible compiler (`g++`, `clang++`, or MSVC)
- CMake 3.20+
- Git
- Optional: RtMidi for live MIDI streaming mode

RtMidi integration notes (Windows):
- Auto-detected source path: `C:\Users\USER\Downloads\rtmidi-master\rtmidi-master`
- Override manually: `-DMOODMUSIC_RTMIDI_SOURCE_DIR="C:/path/to/rtmidi"`

### Clone

```bash
git clone <your-repo-url>
cd mood-music-generator-cpp
```

## ▶️ Build & Run

### Standard Build (Linux/macOS)

```bash
mkdir build && cd build
cmake ..
make -j
```

### Windows (PowerShell)

```powershell
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

### Run API Server

```bash
./build/mood_music_app --server --host 0.0.0.0 --port 8080
```

Then open: Your Particular Local Host

### CLI Prediction Example

```bash
./build/mood_music_app --text "I feel happy and energized" --mode generative
```

### Train/Refresh Model Weights

```bash
./build/mood_music_app --train --dataset data/sample_dataset.csv --model models/trained_model.bin
```

## 🌐 API Usage

### Endpoint

- `POST /predict`

### Request

```json
{
  "text": "I feel happy",
  "mode": "adaptive",
  "play_live": false
}
```

### Response

```json
{
  "mood": "Happy",
  "confidence": 0.86,
  "mode": "adaptive",
  "songs": [
    "Good as Hell - Lizzo",
    "Best Day Of My Life - American Authors",
    "Walking on Sunshine - Katrina and the Waves"
  ],
  "arrangement": {
    "tempo_bpm": 124,
    "scale": "C Major",
    "instrument": "Piano",
    "mode": "adaptive",
    "midi_event_count": 64
  }
}
```

### Additional Endpoints

- `GET /health`
- `GET /modes`

## 🧪 Testing

Build with tests enabled (default):

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Test coverage includes:

- Predictor mood classification behavior
- Arrangement generation checks
- API contract validation for `/predict`

## 📦 Deployment

### Docker Build

```bash
docker build -t mood-music-generator-cpp .
```

### Docker Run

```bash
docker run --rm -p 8080:8080 mood-music-generator-cpp
```

App will be available at: [http://localhost:8080](http://localhost:8080)

## 🔮 Future Scope

- Replace keyword model with on-device embeddings or lightweight transformer inference
- Add playlist integration with Spotify/YouTube APIs
- Add user profiles and long-term mood history
- Add model calibration and A/B testing for recommendation quality
- Export generated MIDI to `.mid` files and DAW-ready packs

---

## Project Tree

```text
mood-music-generator-cpp/
├── src/
│   ├── main.cpp
│   ├── model.cpp
│   ├── predictor.cpp
│   └── utils.cpp
├── include/
│   ├── model.hpp
│   ├── predictor.hpp
│   └── utils.hpp
├── data/
│   └── sample_dataset.csv
├── models/
│   └── trained_model.bin
├── api/
│   ├── server.cpp
│   └── routes.cpp
├── tests/
│   └── test_model.cpp
├── frontend/
│   ├── index.html
│   ├── styles.css
│   └── script.js
├── build/
│   └── .gitkeep
├── CMakeLists.txt
├── README.md
├── LICENSE
├── .gitignore
└── Dockerfile
```
