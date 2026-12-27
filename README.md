<img src="assets/claudette.svg" alt="Claudette logo" width="120">

# Claudette

Ask Claude a question from your wrist. Claudette is a voice Q&A app for the
Pebble 2 Duo: speak a question into the watch, then read and hear a short answer.

> **Status: early development.** You can ask by voice and read Claude's
> answer. It isn't read aloud yet. See the roadmap below.

## How it will work

1. **Ask:** press Select and speak. The watch turns your speech into text.
2. **Think:** the Pebble app on your phone sends the question to the Claude API,
   with instructions to keep the answer to 1-3 short, plain sentences.
3. **Answer:** the answer appears on the watch and is read aloud through its speaker.

| Part | Runs on | Job |
| --- | --- | --- |
| Watch app (C) | Pebble 2 Duo | Buttons, voice input, text, speaker |
| Phone code (PebbleKit JS) | Pebble phone app | Settings, Claude, speech |

## Roadmap

- [x] Project setup
- [x] Screens (with a fake answer)
- [x] Logo
- [x] Voice input
- [x] Watch-to-phone messages
- [x] Audio streaming test
- [x] Claude answers and settings page
- [ ] Spoken answers
- [ ] Follow-up questions, quick launch and web search
- [ ] Polish and app store assets

The watch has no built-in text-to-speech, so spoken answers will be streamed from
the phone over Bluetooth. On a real Pebble 2 Duo this ran at 23 KB/s, and basic
speech quality needs 8. To try it, hold Select on the first screen: the watch plays
a short tune, then shows the speed it measured.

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

`flint` is the SDK's name for the Pebble 2 Duo.

## Acknowledgements

[Claude for Pebble](https://github.com/breitburg/claude-for-pebble) by Ilia
Breitburg was a helpful reference. Claudette's code is written separately.

Claudette is an independent project, not affiliated with or endorsed by
Anthropic. Claude is a trademark of Anthropic.
