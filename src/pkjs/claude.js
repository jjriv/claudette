// Asks Claude a question and returns a short answer that suits a small screen.
// Uses XMLHttpRequest because Pebble's phone JavaScript can't run Anthropic's library.

var API_URL = 'https://api.anthropic.com/v1/messages';
var MODEL = 'claude-haiku-5-5';
var TIMEOUT_MS = 25000;  // Shorter than the watch's own 30 seconds

// Claude's private thinking counts towards this too, so it is well above what a short
// answer needs. It is a safety limit. The instructions below keep answers short.
var MAX_TOKENS = 2048;

// The watch has room for 1280 bytes, and a character can take three of them.
var MAX_ANSWER_CHARS = 400;

function getInstructions() {
  return [
    'You are Claudette, a voice assistant on a small smartwatch.',
    'Your answer is shown on a tiny screen and may be read aloud.',
    '',
    'Answer in 1 to 3 short sentences, using 50 words at most.',
    'Give the answer first, then only the detail that matters most.',
    'Write plain spoken sentences: no lists, headings, markdown, emoji or links.',
    'Do not offer more help or ask a question back, unless you cannot answer without it.',
    'If a full answer would be long, give the single most useful part.',
    '',
    'The question came from speech recognition, so allow for misheard words.',
    'You cannot look things up. If the answer depends on live information, such as',
    'weather, news, scores or prices, say briefly that you cannot check it.',
    'If you are not sure of something, say so in a few words.',
    '',
    'The date and time where the user is: ' + new Date().toString() + '.'
  ].join('\n');
}

// Makes sure an answer fits, ending it at a whole sentence if it has to be cut.
function tidyAnswer(text, wasCutOff) {
  var answer = text.replace(/\*\*|`/g, '').replace(/\s+/g, ' ').trim();
  if (answer.length <= MAX_ANSWER_CHARS && !wasCutOff) {
    return answer;
  }
  // Look one character further, to see whether a full stop really ends a sentence.
  var sentences = (answer + (wasCutOff ? '' : ' '))
    .slice(0, MAX_ANSWER_CHARS + 1)
    .match(/^.*[.!?]["')]?(?=\s)/);
  if (sentences) {
    return sentences[0];
  }
  var words = answer.slice(0, MAX_ANSWER_CHARS - 3);
  return words.replace(/\s+\S*$/, '') + '...';
}

// These are shown in large text on the watch, so they need to be short.
function describeError(status) {
  switch (status) {
    case 401: return 'API key not accepted';
    case 402: return 'Out of API credit';
    case 403: return 'API key not allowed';
    case 429: return 'API limit reached';
  }
  return status >= 500 ? 'Claude is busy' : 'Claude error ' + status;
}

function readAnswer(responseText) {
  var response = JSON.parse(responseText);
  if (response.stop_reason === 'refusal') {
    return "Sorry, I can't help with that one.";
  }
  // The reply is a list of blocks, and thinking can come before the text.
  var text = response.content.filter(function(block) {
    return block.type === 'text';
  }).map(function(block) {
    return block.text;
  }).join('');
  return tidyAnswer(text, response.stop_reason === 'max_tokens');
}

// Calls back once, with either an error message or an answer: callback(error, answer).
function ask(question, apiKey, callback) {
  var request = new XMLHttpRequest();
  request.open('POST', API_URL);
  request.timeout = TIMEOUT_MS;
  request.setRequestHeader('Content-Type', 'application/json');
  request.setRequestHeader('x-api-key', apiKey);
  request.setRequestHeader('anthropic-version', '2023-06-01');
  // Needed where the Pebble app runs this code in a web view. The usual danger is
  // showing your key to a website's visitors, but this key belongs to the phone's owner.
  request.setRequestHeader('anthropic-dangerous-direct-browser-access', 'true');

  request.onload = function() {
    if (request.status !== 200) {
      // The details help with debugging, and don't include the key.
      console.log('Claude error ' + request.status + ': ' + request.responseText);
      callback(describeError(request.status));
      return;
    }
    var answer = '';
    try {
      answer = readAnswer(request.responseText);
    } catch (error) {
      console.log('Could not read the reply: ' + error.message);
    }
    if (answer) {
      callback(null, answer);
    } else {
      callback('Claude sent no answer');
    }
  };
  request.onerror = function() {
    callback("Can't reach Claude");
  };
  request.ontimeout = function() {
    callback('Claude took too long');
  };

  request.send(JSON.stringify({
    model: MODEL,
    max_tokens: MAX_TOKENS,
    output_config: { effort: 'low' },  // The quickest setting, good for simple questions
    system: getInstructions(),
    messages: [{ role: 'user', content: question }]
  }));
}

module.exports = { ask: ask, tidyAnswer: tidyAnswer };
