<img src="assets/claudette.svg" alt="Claudette logo" width="120">

# Claudette

Ask Claude a question from your wrist. Claudette is a voice Q&A app for the
Pebble 2 Duo, Time 2 and Round 2: speak a question into the watch, then read a
short answer.

> **Status: early development.** You can ask by voice and read Claude's
> answer. See the roadmap below for what's next.

## How it works

1. **Ask:** open the app and speak. Pebble turns your speech into text. To ask again,
   press Select.
2. **Think:** the Pebble app on your phone sends the question to the Claude API,
   with instructions to keep the answer to 1-3 short, plain sentences.
3. **Answer:** the watch buzzes and shows the answer, which you can scroll.

| Part | Runs on | Job |
| --- | --- | --- |
| Watch app (C) | Pebble | Buttons, voice input, text |
| Phone code (PebbleKit JS) | Pebble phone app | Settings, Claude |

## Roadmap

- [x] Project setup
- [x] Screens (with a fake answer)
- [x] Logo
- [x] Voice input
- [x] Watch-to-phone messages
- [x] Claude answers and settings page
- [x] Follow-up questions
- [x] Start listening when the app opens
- [ ] Polish and app store assets

**Follow-up questions:** press Select on an answer to ask another. Claudette sends up to
five earlier questions and answers with it, so you can ask "how far is that in
kilometers?" It forgets them when you close the app.

**Text only:** this is by design. The watch can't turn text into speech itself, and
using a voice service would mean another account and key for everyone who installs it.

## Requirements

You need your own Claude API key, with some credit on the account:

1. Create a key at [platform.claude.com](https://platform.claude.com).
2. In the Pebble app on your phone, open Claudette's settings (the gear icon).
3. Paste the key and save.

The key is saved on your phone. It is sent only to Anthropic, never to the watch.
Don't enter a real key in the emulator: its settings page opens through a website
that doesn't use HTTPS. Never commit a key to this repo.

## Building

Install the [Pebble SDK](https://developer.repebble.com/sdk/), then:

```sh
npm install                        # fetches Clay, used for the settings page
pebble build
pebble install --emulator flint    # run in the emulator
pebble install --phone <ip>        # run on your watch
```

`flint` is the SDK's name for the Pebble 2 Duo, `emery` is the Pebble Time 2, and
`gabbro` is the Pebble Round 2. The two newer watches have only been tested in the
emulator.

## Acknowledgements

[Claude for Pebble](https://github.com/breitburg/claude-for-pebble) by Ilia
Breitburg was a helpful reference. Claudette's code is written separately.

Claudette is an independent project, not affiliated with or endorsed by
Anthropic. Claude is a trademark of Anthropic.
