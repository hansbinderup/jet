# Jet sandbox

A static page for trying Jet in the browser. `python3 demo/build.py` writes
`dist/demo/jet-sandbox.html`: one self-contained file with the generated
`jet.js`, the examples and the sandbox host functions inlined, so it opens
straight from disk (no server, no `npm install`).

The live copy is at https://hansbinderup.github.io/jet/, rebuilt from `main`
on every push by `.github/workflows/pages.yml`.

```
demo/sandbox.html         the page: markup and CSS, with @@ placeholders
demo/app/*.js             the page's scripts (one module scope, order in build.py):
                            common.js      highlighting, JSON formatting, the code editor
                            result.js      output rendering and the Pretty / JSON toggle
                            playground.js  the Examples view
                            builder.js     the Build your own view
                            reference.js   the Reference view, rendered from spec/jet.spec.json
                            runtimes.js    the Use in your app view, from demo/runtimes/
                            main.js        views and routing
demo/functions.js         host functions the sandbox registers (matches, fetch, ...)
demo/examples/*.json      one example each, listed in file-name order
demo/build.py             generates jet.js and fills the placeholders
demo/check-examples.mjs   loads and evaluates every example; part of npm run test:js
demo/runtimes/            the same small programs in JavaScript, Python, C++ and C#, with their rules
demo/check-runtimes.mjs   runs them all and checks what they print (npm run test:runtime-examples,
                          node demo/check-runtimes.mjs cpp for C++ and ... csharp for C#)
```

The page has four views, each with a link of its own:

* **Examples** (`#<example-id>`, or `#s=...` for a shared edit): the raw rule and
  inputs in editors, with outputs shown as a table or as JSON.
* **Build your own** (`#build`, or `#build=...` for a shared rule): a form for
  inputs, steps and record types that writes the JSON and shows each step's
  value or error as you type. "Remix in builder" opens any example here.
* **Use in your app** (`#use`, `#use/<lang>`, `#use/<lang>/<section>`): install
  steps and a few programs (load and evaluate, your own functions, errors,
  validate) with a JavaScript / Python / C++ / C# picker. Every language does the
  same thing; the choice is remembered.
* **Reference** (`#reference`, `#reference/<function>`): every operator and
  function from `spec/jet.spec.json`, so a new spec entry shows up without
  touching the page.

## Adding a runtime example

Add an entry to `scenarios` in `demo/runtimes/runtimes.json` (id, title,
summary, the rule files it reads, and what each language prints), then one
file per language: `<id>.js`, `<id>.py`, `<id>.cpp` and `<id>.cs`. Each is a
complete program that reads its rules from the current folder and imports the
runtime as a user would (`@jet-lang/runtime`, `jet_runtime`, `<jet/jet.hpp>`,
`using Jet;` in a console app with implicit usings).
`demo/check-runtimes.mjs` runs each one in a temporary folder with its rule
files and fails if it prints anything else, or if the languages disagree. A new
language needs an entry in `languages` and a runner in that script.

## Adding an example

Add `demo/examples/NN-some-name.json`:

```json
{
  "title": "Shown in the sidebar",
  "category": "Sidebar group, e.g. Devices",
  "summary": "One or two sentences shown above the editors.",
  "functions": ["matches"],
  "program": { "jet": "0.1", "inputs": {}, "steps": {}, "outputs": [] },
  "inputs": {}
}
```

`functions` is optional and documents which sandbox host functions the
example uses. A link ending in `#some-name` (for example
`https://hansbinderup.github.io/jet/#some-name`) opens the example
directly. Examples in the `Errors` category are expected to fail (a file name
containing `load` must fail to load, any other must fail at evaluation); every
other example must evaluate. Run `npm run test:js` to check.

The page follows a dark developer-tool style (JetBrains Mono and IBM Plex
Sans, a green run accent), picked with the
[ui-ux-pro-max](https://github.com/nextlevelbuilder/ui-ux-pro-max-skill)
design system generator.
