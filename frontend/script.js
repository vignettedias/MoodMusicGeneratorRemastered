const form = document.getElementById("predict-form");
const resultPanel = document.getElementById("result-panel");
const errorPanel = document.getElementById("error-panel");

const moodEl = document.getElementById("mood");
const confidenceEl = document.getElementById("confidence");
const modeOutputEl = document.getElementById("mode-output");
const songsEl = document.getElementById("songs");
const tempoEl = document.getElementById("tempo");
const scaleEl = document.getElementById("scale");
const instrumentEl = document.getElementById("instrument");
const eventCountEl = document.getElementById("event-count");
const playbackMessageEl = document.getElementById("playback-message");
const errorTextEl = document.getElementById("error-text");

const DEFAULT_BACKEND = "http://localhost:8080";
const STORAGE_KEY = "mood_api_base";

function resolveApiBase() {
  if (window.MOOD_API_BASE && typeof window.MOOD_API_BASE === "string") {
    return window.MOOD_API_BASE.trim().replace(/\/$/, "");
  }

  const fromStorage = localStorage.getItem(STORAGE_KEY);
  if (fromStorage) {
    return fromStorage.trim().replace(/\/$/, "");
  }

  if (window.location.protocol === "file:" || window.location.port === "8000") {
    return DEFAULT_BACKEND;
  }

  return "";
}

const API_BASE = resolveApiBase();
const PREDICT_URL = API_BASE ? `${API_BASE}/predict` : "/predict";

console.info("[MoodUI] API base resolved to:", API_BASE || "same-origin");
console.info("[MoodUI] Predict URL:", PREDICT_URL);

if (window.location.protocol === "file:") {
  console.warn(
    "[MoodUI] You opened frontend via file://. Serve it via HTTP (e.g. python -m http.server 8000) to avoid fetch/CORS issues."
  );
}

form.addEventListener("submit", async (event) => {
  event.preventDefault();

  errorPanel.hidden = true;
  resultPanel.hidden = true;

  const text = document.getElementById("text").value.trim();
  const mode = document.getElementById("mode").value;
  const playLive = document.getElementById("play-live").checked;
  const requestPayload = { text, mode, play_live: playLive };

  console.log("[MoodUI] Sending request:", {
    url: PREDICT_URL,
    method: "POST",
    payload: requestPayload,
  });

  try {
    const response = await fetch(PREDICT_URL, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
      },
      body: JSON.stringify(requestPayload),
    });

    console.log("[MoodUI] Response status:", response.status, response.statusText);

    const rawBody = await response.text();
    let payload = {};

    try {
      payload = rawBody ? JSON.parse(rawBody) : {};
    } catch (jsonError) {
      console.error("[MoodUI] Response is not valid JSON:", rawBody, jsonError);
      throw new Error(`Backend returned non-JSON response (HTTP ${response.status}).`);
    }

    if (!response.ok) {
      const message = payload.error || `Request failed with HTTP ${response.status}`;
      throw new Error(message);
    }

    moodEl.textContent = payload.mood;
    confidenceEl.textContent = Number(payload.confidence).toFixed(2);
    modeOutputEl.textContent = payload.mode;

    songsEl.innerHTML = "";
    for (const song of payload.songs || []) {
      const li = document.createElement("li");
      li.textContent = song;
      songsEl.appendChild(li);
    }

    const arrangement = payload.arrangement || {};
    tempoEl.textContent = arrangement.tempo_bpm ?? "N/A";
    scaleEl.textContent = arrangement.scale ?? "N/A";
    instrumentEl.textContent = arrangement.instrument ?? "N/A";
    eventCountEl.textContent = arrangement.midi_event_count ?? "N/A";

    const playback = payload.playback || {};
    playbackMessageEl.textContent = playback.message || "No playback status available.";

    resultPanel.hidden = false;
  } catch (error) {
    console.error("[MoodUI] Fetch failed:", error);

    const troubleshootingHint =
      "Check that backend is running on http://localhost:8080 and /predict accepts POST.";

    errorTextEl.textContent = `${error.message} ${troubleshootingHint}`;
    errorPanel.hidden = false;
  }
});
