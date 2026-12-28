// Runs in the Pebble app on the phone, starting and stopping with the watch app.
// The names in these messages (Question, Answer...) are listed in package.json
// under messageKeys. The watch sees the same ones as MESSAGE_KEY_Question, etc.

var claude = require('./claude');
var settings = require('./settings');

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

  // The watch counts from 1 each time the app opens, so this is a new conversation.
  if (requestId === 1) {
    claude.forgetConversation();
  }

  var apiKey = settings.getApiKey();
  if (!apiKey) {
    sendToWatch({ Error: 'Add your API key in the Pebble app', RequestId: requestId }, 3);
    return;
  }
  // A key with a stray character, such as a curly quote, can't work. Say so here, and
  // never send it.
  if (!settings.isUsableKey(apiKey)) {
    sendToWatch({ Error: 'Check your API key', RequestId: requestId }, 3);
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
