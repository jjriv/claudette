// What the settings page contains. Clay turns this list into a web page.
module.exports = [
  { type: 'heading', defaultValue: 'Claudette' },
  {
    type: 'section',
    items: [
      { type: 'heading', defaultValue: 'Claude' },
      {
        type: 'text',
        defaultValue: 'Create a key at platform.claude.com and paste it here. ' +
          'Each question you ask is charged to that account.'
      },
      {
        type: 'input',
        messageKey: 'ApiKey',  // The name it is saved under
        label: 'Claude API key',
        defaultValue: '',
        description: 'Saved on this phone, and only sent to Anthropic.',
        attributes: {
          type: 'password',
          placeholder: 'sk-ant-...',
          autocapitalize: 'off',
          autocorrect: 'off',
          autocomplete: 'off',
          spellcheck: 'false'
        }
      }
    ]
  },
  { type: 'submit', defaultValue: 'Save' }
];
