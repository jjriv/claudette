// The watch draws an empty box for any character its font doesn't have.
// This swaps the common ones for something it can draw. The font does have accented
// letters, curly quotes, dashes and most fractions, so those are left alone.

var REPLACEMENTS = {
  '\u00d7': 'x',    // multiplication sign
  '\u2010': '-',    // hyphens that look ordinary but aren't
  '\u2011': '-',
  '\u2012': '-',
  '\u2015': '-',
  '\u201b': "'",
  '\u2032': "'",    // feet or minutes
  '\u2033': '"',    // inches or seconds
  '\u2153': ' 1/3',
  '\u2154': ' 2/3',
  '\u2155': ' 1/5',
  '\u2156': ' 2/5',
  '\u2157': ' 3/5',
  '\u2158': ' 4/5',
  '\u2159': ' 1/6',
  '\u215a': ' 5/6',
  '\u215b': ' 1/8',
  '\u215c': ' 3/8',
  '\u215d': ' 5/8',
  '\u215e': ' 7/8',
  '\u2103': '\u00b0C',
  '\u2109': '\u00b0F',
  '\u2190': '<-',
  '\u2215': '/',    // division slash
  '\u2217': '*',
  '\u223c': '~',
  '\u22c5': 'x',    // multiplication dot
  '\u03bc': '\u00b5'  // two versions of the micro sign
};

var RAISED = '\u2070\u00b9\u00b2\u00b3\u2074\u2075\u2076\u2077\u2078\u2079';
var LOWERED = '\u2080\u2081\u2082\u2083\u2084\u2085\u2086\u2087\u2088\u2089';

// Symbols from U+2000 to U+2BFF that the font does have.
var DRAWABLE_SYMBOLS = '\u2013\u2014\u2018\u2019\u201a\u201c\u201d\u201e\u2020\u2021' +
  '\u2022\u2026\u2030\u2039\u203a\u2044\u20ac\u2122\u2192\u2212\u221a\u221e\u2248' +
  '\u2260\u2264\u2265';

function toWatchText(text) {
  var changed = {};
  function note(character) {
    changed['U+' + character.charCodeAt(0).toString(16)] = true;
  }

  var result = text
    // Raised digits: the font only has 1, 2 and 3, so 10 to the 24th becomes 10^24.
    .replace(/[\u2070\u00b9\u00b2\u00b3\u2074-\u2079\u207b]+/g, function(digits) {
      if (/^[\u00b9\u00b2\u00b3]+$/.test(digits)) {
        return digits;
      }
      note(digits);
      return '^' + digits.replace(/./g, function(digit) {
        return digit === '\u207b' ? '-' : RAISED.indexOf(digit);
      });
    })
    // Lowered digits, as in H2O.
    .replace(/[\u2080-\u2089]/g, function(digit) {
      note(digit);
      return LOWERED.indexOf(digit);
    })
    // Odd-width spaces, then characters that are invisible.
    .replace(/[\u2000-\u200a\u202f\u205f]/g, ' ')
    .replace(/[\u00ad\u200b-\u200f\u2028-\u202e\u2060-\u206f\ufe00-\ufe0f\ufeff]/g, '')
    // Everything else: swap it, keep it, or drop symbols and emoji the font lacks.
    .replace(/[\u00d7\u03bc\u2010-\u2bff\ud800-\udfff]/g, function(character) {
      if (DRAWABLE_SYMBOLS.indexOf(character) >= 0) {
        return character;
      }
      note(character);
      return REPLACEMENTS[character] || '';
    });

  var codes = Object.keys(changed);
  if (codes.length > 0) {
    console.log('Replaced characters the watch cannot draw: ' + codes.join(' '));
  }
  return result;
}

module.exports = toWatchText;
