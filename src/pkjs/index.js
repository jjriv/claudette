// Runs in the Pebble app on the phone, starting and stopping with the watch app.
// The names in these messages (Question, Answer...) are listed in package.json
// under messageKeys. The watch sees the same ones as MESSAGE_KEY_Question, etc.

var claude = require('./claude');
var settings = require('./settings');

var RETRY_DELAY_MS = 500;

// Sound is sent as 8,000 one-byte samples a second, so it must travel at 8 KB/s or more.
var SAMPLES_PER_SECOND = 8000;

// Bigger pieces travel faster. Measured on a Pebble 2 Duo: 4000 bytes gave 23.4 KB/s,
// 2000 gave 17.3 and 1000 gave 13.1. The watch has room for 4000 (MAX_AUDIO_BYTES).
var PIECE_BYTES = 4000;

var latestRequestId = 0;

// Sends a message to the watch, trying again if it doesn't get through.
function sendToWatch(message, triesLeft) {
  Pebble.sendAppMessage(message, null, function() {
    console.log('Message to watch failed, tries left: ' + triesLeft);
    if (triesLeft > 0) {
      setTimeout(function() {
        sendToWatch(message, triesLeft - 1);
      }, RETRY_DELAY_MS);
    }
  });
}

// Makes a five second tune for the audio test, until there is speech to send.
function makeTestTune() {
  var notes = [262, 330, 392, 523, 392];  // In Hz, one second each
  var samples = [];
  for (var i = 0; i < notes.length * SAMPLES_PER_SECOND; i++) {
    var seconds = i / SAMPLES_PER_SECOND;
    var fade = 1 - seconds % 1;  // Each note dies away, like a bell
    var wave = Math.sin(2 * Math.PI * notes[Math.floor(seconds)] * seconds);
    samples.push(Math.round(100 * fade * wave) & 255);  // Negative numbers as one byte
  }
  return samples;
}

// Sends a clip in pieces. Each piece waits until the watch has confirmed the last one.
function sendAudio(clip, offset, requestId, triesLeft) {
  if (offset >= clip.length || requestId !== latestRequestId) {
    return;  // Finished, or the user has moved on to something else
  }
  Pebble.sendAppMessage({
    RequestId: requestId,
    AudioTotal: clip.length,
    AudioOffset: offset,
    AudioData: clip.slice(offset, offset + PIECE_BYTES)
  }, function() {
    sendAudio(clip, offset + PIECE_BYTES, requestId, 3);
  }, function() {
    console.log('Audio piece at ' + offset + ' failed, tries left: ' + triesLeft);
    if (triesLeft > 0) {
      sendAudio(clip, offset, requestId, triesLeft - 1);
    }
  });
}

// The watch holds its questions until it knows this code is running.
Pebble.addEventListener('ready', function() {
  sendToWatch({ PhoneReady: 1 }, 3);
});

Pebble.addEventListener('appmessage', function(event) {
  var question = event.payload.Question;
  var requestId = event.payload.RequestId;
  latestRequestId = requestId;
  if (event.payload.AudioTest) {
    sendAudio(makeTestTune(), 0, requestId, 3);
    return;
  }
  if (!question) {
    return;
  }

  var apiKey = settings.getApiKey();
  if (!apiKey) {
    sendToWatch({ Error: 'Add your API key in the Pebble app', RequestId: requestId }, 3);
    return;
  }
  claude.ask(question, apiKey, function(error, answer) {
    // Return the same number, so the watch can tell which question this answers.
    if (error) {
      sendToWatch({ Error: error, RequestId: requestId }, 3);
    } else {
      sendToWatch({ Answer: answer, RequestId: requestId }, 3);
    }
  });
});
