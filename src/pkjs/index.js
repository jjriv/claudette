// Runs in the Pebble app on the phone, starting and stopping with the watch app.
// The names in these messages (Question, Answer...) are listed in package.json
// under messageKeys. The watch sees the same ones as MESSAGE_KEY_Question, etc.

// Stands in for Claude until step 6.
var FAKE_DELAY_MS = 1000;

var RETRY_DELAY_MS = 500;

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

// Calls back with the answer later, because Claude will take time to reply too.
function getAnswer(question, callback) {
  setTimeout(function() {
    callback('Hello from your phone! You asked: ' + question);
  }, FAKE_DELAY_MS);
}

// The watch holds its questions until it knows this code is running.
Pebble.addEventListener('ready', function() {
  sendToWatch({ PhoneReady: 1 }, 3);
});

Pebble.addEventListener('appmessage', function(event) {
  var question = event.payload.Question;
  var requestId = event.payload.RequestId;
  if (!question) {
    return;
  }
  getAnswer(question, function(answer) {
    // Return the same number, so the watch can tell which question this answers.
    sendToWatch({ Answer: answer, RequestId: requestId }, 3);
  });
});
