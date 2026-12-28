<img src="assets/claudette.svg" alt="Claudette logo" width="120">

# Claudette

Ask Claude a question from your wrist. Claudette is a voice Q&A app for the
[Pebble 2 Duo](https://repebble.com/products/pebble-2-duo),
[Pebble Time 2](https://repebble.com/watch#pt2) and
[Pebble Round 2](https://repebble.com/watch#pr2): speak a question into the watch, then
read a short answer.

**[Install from the Pebble appstore](https://apps.repebble.com/77e8bcfe6ab34f4a95d963eb)**

| [Pebble 2 Duo](https://repebble.com/products/pebble-2-duo) | [Pebble Time 2](https://repebble.com/watch#pt2) | [Pebble Round 2](https://repebble.com/watch#pr2) |
| :---: | :---: | :---: |
| <img src="store/watches/flint-question.png" alt="Pebble 2 Duo showing the question: How far away is the moon?" width="196"> | <img src="store/watches/emery-question.png" alt="Pebble Time 2 showing the question: How far away is the moon?" width="256"> | <img src="store/watches/gabbro-question.png" alt="Pebble Round 2 showing the question: How far away is the moon?" width="290"> |
| <img src="store/watches/flint-answer.png" alt="Pebble 2 Duo showing the answer: About 384,400 kilometers on average" width="196"> | <img src="store/watches/emery-answer.png" alt="Pebble Time 2 showing the answer: About 384,400 kilometers on average" width="256"> | <img src="store/watches/gabbro-answer.png" alt="Pebble Round 2 showing the answer: About 384,400 kilometers on average" width="290"> |

## Features

- **Quick to use:** it starts listening as soon as you open it.
- **Short answers:** one to three sentences, written for a small screen.
- **Follow-up questions:** press Select on an answer and ask "how long would it take to
  drive there?" Claudette remembers your last five questions until you close it.
- **Your own key:** it is saved on your phone and sent only to Anthropic.

Claudette can't look things up online, so it can't answer questions about today's
weather, news or scores.

## Setup

Claudette uses your own Claude API key. Each question costs a small fraction of a cent.

### Create a Claude API key

1. Sign in to the [Claude Console](https://platform.claude.com), or create an account.
   This is separate from a claude.ai account.
2. Add some credit on the [Billing](https://platform.claude.com/spending/billing) page.
   The smallest amount is $5, which should cover more than 10,000 questions. Credit
   expires after a year, so you'd have to ask nearly 30 questions a day to use it all.
   Claude Max, Ultra and Team plans include
   [monthly API credits](https://platform.claude.com/docs/en/about-claude/api-credits-for-subscribers)
   you can claim instead.
3. On the [API keys](https://platform.claude.com/keys/api-keys) page, click **Create key**.
   For **Scope**, pick a workspace rather than **Organization**.
4. Copy the key. It is only shown once.

### Add it to Claudette

1. In the Pebble app on your phone, open Claudette's settings.
2. Paste the key and save.
3. Open Claudette on your watch and ask something.

**Your key is kept private.** It is saved in the Pebble app on your phone (and in your
phone's own backups), and sent only to Anthropic, over an encrypted connection.

## Buttons

| Button | What it does |
| --- | --- |
| Select | Ask a question, ask a follow-up, or try again |
| Up / Down | Scroll the answer |
| Back | Return to the start screen, then close the app |

## If something goes wrong

| Message | What to do |
| --- | --- |
| Add your API key in the Pebble app | Follow the setup steps above |
| API key not accepted | Check the key, or create a new one |
| Out of API credit | Add credit in the Claude Console |
| Voice is off in the Pebble app | Turn on voice input in the Pebble app |
| Phone not connected | Check Bluetooth, and that the Pebble app is running |

## How it works

1. Pebble turns your speech into text.
2. The Pebble app on your phone sends the question, with your last few questions and
   answers, to the Claude API.
3. The watch buzzes and shows the answer.

Claudette uses [Claude Haiku 5.5](https://platform.claude.com/docs/en/models/haiku-5-5/overview),
the fastest and least expensive of the current Claude models. That keeps the wait short and
each question cheap, and it is a great conversationalist, which suits short answers and
follow-up questions.

| Part | Runs on | Job |
| --- | --- | --- |
| [Watch app](src/c) (C) | Pebble | Buttons, voice input, text |
| [Phone code](src/pkjs) (JavaScript) | Pebble phone app | Settings, Claude |

## Building from source

Install the [Pebble SDK](https://developer.repebble.com/sdk/), then:

```sh
npm install                        # fetches Clay, used for the settings page
pebble build
pebble install --emulator flint    # run in the emulator
pebble install --cloudpebble       # run on your watch
```

`flint` is the SDK's name for the Pebble 2 Duo, `emery` is the Pebble Time 2, and
`gabbro` is the Pebble Round 2. The Time 2 and Round 2 have only been tested in the
emulator.

Don't enter a real API key in the emulator: its settings page opens through a website
that doesn't use HTTPS.

## Credits

Made by [jjriv](https://jjriv.com).

[Claude for Pebble](https://github.com/breitburg/claude-for-pebble) by Ilia Breitburg was
a helpful reference. Claudette's code is written separately.

Claudette is an independent project, not affiliated with or endorsed by Anthropic.
Claude is a trademark of Anthropic.
