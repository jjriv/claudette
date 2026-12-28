# App store listing

Everything to enter in the [Developer Dashboard](https://developer.repebble.com/dashboard).

| Field | Value |
| --- | --- |
| App file | `build/clauditte.pbw` |
| App name | Clauditte |
| Category | Tools & Utilities |
| Website URL | https://jjriv.com |
| Source code URL | https://github.com/jjriv/clauditte |
| Small icon | `store/icon-small.png` |
| Large icon | `store/icon-large.png` |
| Banner, one per watch | `store/banner-flint.png`, `store/banner-emery.png`, `store/banner-gabbro.png` |
| Screenshots, five per watch | `store/screenshots/` |
| Release notes | First release. |

In the file names, `flint` is the Pebble 2 Duo, `emery` the Time 2 and `gabbro` the Round 2.
The store doesn't allow a watch frame around screenshots, so the framed pictures in
`store/watches/` are only for the README.

## Description

```text
Ask Claude a question from your wrist. Open Clauditte, speak, and read a short answer.

- Starts listening as soon as you open it
- Answers in one to three short sentences
- Press Select to ask a follow-up question

YOU NEED A CLAUDE API KEY
Clauditte uses your own key, and each question costs a small fraction of a cent.
1. Sign in or create an account at platform.claude.com. This is separate from a claude.ai account.
2. Add some credit under Billing. Claude Max, Ultra and Team plans include monthly API credits you can claim instead.
3. On the API keys page, create a key. For Scope, pick a workspace, not Organization. Copy the key.
4. In the Pebble app on your phone, open Clauditte's settings, paste the key and save.

GOOD TO KNOW
- Clauditte can't look things up online, so it can't tell you today's weather, news or scores.
- Voice input must be turned on in the Pebble app.
- Your key stays on your phone and is sent only to Anthropic. Your questions go from your phone to Anthropic to be answered.

Clauditte is an independent app, not affiliated with or endorsed by Anthropic. Claude is a trademark of Anthropic.
```
