// The settings page, opened from the gear icon beside the app in the Pebble app.
var Clay = require('@rebble/clay');
var config = require('./config');

// Clay normally sends every setting to the watch. The API key should stay on the
// phone, so turn that off and handle the page opening and closing here.
var clay = new Clay(config, null, { autoHandleEvents: false });

Pebble.addEventListener('showConfiguration', function() {
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function(event) {
  if (event && event.response) {
    clay.getSettings(event.response, false);  // Also saves them in localStorage
  }
});

// Returns the saved key, or an empty string if there isn't one.
function getApiKey() {
  try {
    var saved = JSON.parse(localStorage.getItem('clay-settings')) || {};
    return (saved.ApiKey || '').trim();
  } catch (error) {
    return '';
  }
}

// Keys only have plain letters, digits and symbols. Copying one can pick up something
// else, like a curly quote, a space in the middle or an invisible character.
function isUsableKey(key) {
  return /^[\x21-\x7e]+$/.test(key);
}

module.exports = { getApiKey: getApiKey, isUsableKey: isUsableKey };
