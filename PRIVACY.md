# Fortuan: privacy policy

Fortuan has no account, no advertising, no analytics and no crash reporting. Songs, recordings and settings stay on your computer.
The makers of Fortuan run no server and receive nothing from the app.

Fortuan goes online only for the things below. As with any download, the service that answers sees your IP address.

| When | Where to | What is sent | How to turn it off |
| --- | --- | --- | --- |
| Looking for a new version: at start and at most every four hours while it runs | GitHub (`github.com`) | A plain request for the version list. Nothing about you, your computer or your songs | Settings > General > "Look for new versions by itself" |
| Installing an update or going back to an older version, when you click it | GitHub | A plain download request | Don't click it |
| Getting an AI model or the Cortex training helper, when you first use a feature that needs it (stem splitting, voices, Cortex, searching your samples by how they sound) | GitHub and Hugging Face (`huggingface.co`) | A plain download request. The model then runs on your computer; your audio and what you type in the sample search are not uploaded | Don't use the feature |
| Looking for makers' logos: after a look for plug-ins | The web site of each well-known maker whose plug-ins you have (the sites are listed in `native/app/plugins/plug_catalog.txt`), once per maker, and GitHub (`raw.githubusercontent.com`) once a week for a newer list of well-known plug-ins | A plain request for the site's page and its icon, or for the list. Nothing about you, your computer, your songs or which plug-ins you have; a maker's site can tell that somebody who has one of its plug-ins uses Fortuan | Settings > Plug-ins > "Look online for makers' logos" |
| Searching and getting sounds in the Browser's Splice tab, once you signed in there | Splice (`mcp.splice.com`, and the file store it names for a sound you get; the sign-in happens on Splice's own page in your web browser) | What you search for, the sound you ask for, and the key of your sign-in, which stays in your Mac's Keychain or the Windows Credential Manager. Never your password, your songs or your own sounds. Splice's own [privacy policy](https://splice.com/privacy) applies there | Don't sign in, or Splice tab > Options > "Sign out of Splice". The Splice sounds already on your computer are listed without a sign-in |
| Talking to the assistant, if you set it up with an online AI service | The service you chose: Anthropic, Google Gemini, Groq, OpenRouter, OpenAI, or an address you typed in | Your messages, what the assistant needs to know about the open song to answer, and your API key for that service | Don't set up a service, or choose Ollama, which runs on your computer |

API keys are kept in the Windows Credential Manager or the Mac's Keychain; on Linux in the file `~/.config/Fortuan Native/keys.json`, which only you can read.
On Linux the app does not look for new versions by itself.

Plug-ins you install yourself (VST3, CLAP) are other companies' programs and follow their own policies.

The services' own policies: [GitHub](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement),
[Hugging Face](https://huggingface.co/privacy), [Anthropic](https://www.anthropic.com/legal/privacy), [Google](https://policies.google.com/privacy),
[Groq](https://groq.com/privacy-policy), [OpenRouter](https://openrouter.ai/privacy), [OpenAI](https://openai.com/policies/privacy-policy).

Questions: open an [issue](https://github.com/Fortuan-Audio/Fortuan/issues).
