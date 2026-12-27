// Asks Claude a question and returns a short answer that suits a small screen.
// Uses XMLHttpRequest because Pebble's phone JavaScript can't run Anthropic's library.

var toWatchText = require('./watch-text');

var API_URL = 'https://api.anthropic.com/v1/messages';
var MODEL = 'claude-haiku-5-5';
var TIMEOUT_MS = 25000;  // Shorter than the watch's own 30 seconds

// Claude's private thinking counts towards this too, so it is well above what a short
// answer needs. It is a safety limit. The instructions below keep answers short.
var MAX_TOKENS = 2048;

// The watch has room for 1280 bytes, and a character can take three of them.
var MAX_ANSWER_CHARS = 400;

// Claude remembers nothing between requests, so each question is sent along with the
// last few questions and answers. This is only kept while the app is open.
var MAX_REMEMBERED = 5;
var conversation = [];
var latestRequest = null;

function getInstructions() {
  return [
    'You are Claudette, an assistant on a small smartwatch.',
    'The user speaks a question, and reads your answer on a tiny screen.',
    '',
    'Answer in 1 to 3 short sentences, using 50 words at most.',
    'Give the answer first, then only the detail that matters most.',
    'Write plain sentences: no lists, headings, markdown, emoji or links.',
    'Use only ordinary letters, digits and simple punctuation, with no special symbols.',
    'Do not offer more help or ask a question back, unless you cannot answer without it.',
    'If a full answer would be long, give the single most useful part.',
    '',
    'Earlier messages are from the same conversation. Use them when a question refers',
    'back to them, and ignore them when the user changes the subject.',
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
  var answer = toWatchText(text)
    // Removes the stars around *italic* and **bold**, but not the ones in 2*3*4.
    .replace(/(^|[^\w*])(\*{1,3})(\S|\S.*?\S)\2(?![\w*])/g, '$1$3')
    .replace(/`/g, '')
    .replace(/\s+/g, ' ').trim();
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
function describeError(status, details) {
  // Running out of credit can arrive as a general "bad request", so check the wording.
  if (/credit balance/i.test(details)) {
    return 'Out of API credit';
  }
  switch (status) {
    case 401: return 'API key not accepted';
    case 402: return 'Out of API credit';
    case 403: return 'API key not allowed';
    case 429: return 'API limit reached';
  }
  return status >= 500 ? 'Claude is busy' : 'Claude error ' + status;
}

function readAnswer(response) {
  // The reply is a list of blocks, and thinking can come before the text.
  var text = response.content.filter(function(block) {
    return block.type === 'text';
  }).map(function(block) {
    return block.text;
  }).join('');
  return tidyAnswer(text, response.stop_reason === 'max_tokens');
}

function remember(question, answer) {
  conversation.push({ role: 'user', content: question },
                    { role: 'assistant', content: answer });
  conversation = conversation.slice(-2 * MAX_REMEMBERED);
}

function forgetConversation() {
  conversation = [];
}

// Calls back once, with either an error message or an answer: callback(error, answer).
function ask(question, apiKey, callback) {
  var request = new XMLHttpRequest();
  latestRequest = request;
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
      callback(describeError(request.status, request.responseText));
      return;
    }
    var answer = '';
    try {
      var response = JSON.parse(request.responseText);
      if (response.stop_reason === 'refusal') {
        // Not remembered, because it could make Claude refuse the next question too.
        callback(null, "Sorry, I can't help with that one.");
        return;
      }
      answer = readAnswer(response);
    } catch (error) {
      console.log('Could not read the reply: ' + error.message);
    }
    if (answer) {
      // If a newer question has been asked, the user cancelled this one.
      if (request === latestRequest) {
        remember(question, answer);
      }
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
    messages: conversation.concat({ role: 'user', content: question })
  }));
}

module.exports = {
  ask: ask,
  forgetConversation: forgetConversation,
  tidyAnswer: tidyAnswer
};
