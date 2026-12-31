# Jet docs and sandbox

One static page with the docs, the language reference and a playground for
trying Jet in the browser. `python3 demo/build.py` writes
`dist/demo/jet-sandbox.html`: one self-contained file with the generated
`jet.js`, the docs pages, the examples and the sandbox host functions inlined,
so it opens straight from disk (no server, no `npm install`).

The live site is at https://hansbinderup.github.io/jet/, with one copy per
version (see [Versions](#versions)).

```
demo/sandbox.html         the page: markup and CSS, with @@ placeholders
demo/app/*.js             the page's scripts (one module scope, order in build.py):
                            common.js      highlighting, JSON formatting, the code editor
                            autocomplete.js  the completion popup (suggestions from editor/completion.js)
                            result.js      output rendering and the Pretty / JSON toggle
                            playground.js  the sandbox's JSON mode and its explorer list
                            builder.js     the sandbox's Form mode
                            sandbox.js     the sandbox: which rule is open, Form / JSON switching, your draft
                            reference.js   the Reference view, rendered from spec/jet.spec.json
                            runtimes.js    the Use in your app view, from demo/runtimes/
                            micro.js       the micro-jet view, from demo/micro/
                            docs.js        the Docs view and the version picker
                            search.js      site search (Ctrl K, ⌘K or /)
                            main.js        views and routing
editor/completion.js      code completion for any editor; inlined as JetCompletion (see editor/README.md)
demo/docs.json            the docs sidebar: sections and the Markdown file for each page
demo/markdown.py          the small Markdown renderer build.py uses for the docs
demo/functions.js         host functions the sandbox registers (matches, fetch, ...)
demo/examples/*.json      one example each, listed in file-name order
demo/build.py             generates jet.js and fills the placeholders
demo/build_site.py        builds every version for GitHub Pages (_site/)
demo/check-examples.mjs   loads and evaluates every example; part of npm run test:js
demo/check-docs.mjs       loads every rule shown in the docs; part of npm run test:js
demo/runtimes/            the same small programs in JavaScript, Python, C++, C#, Rust, Kotlin, Swift and Dart, with their rules
demo/check-runtimes.mjs   runs them all and checks what they print (npm run test:runtime-examples,
                          node demo/check-runtimes.mjs cpp for C++, ... csharp for C#, ... rust for Rust,
                          ... kotlin for Kotlin, ... swift for Swift, ... dart for Dart)
demo/micro/               micro-jet programs in C++ and C (micro.json lists them), using the rules in demo/runtimes/
demo/check-micro.mjs      builds and runs them, and checks they print what the other runtimes print
                          (npm run test:micro-examples)
```

The page has six views, each with a link of its own:

* **Docs** (the start page, `#docs/<page>`, `#docs/<page>/<heading>`): the
  guides, the language specification split into one page per section, the
  runtime guides, and the changelog. Every rule shown in the docs has
  a **Try it** button that opens it in the sandbox.
* **Sandbox** (`#sandbox`, `#draft`, `#examples`, `#<example-id>`, `#s=...` for
  a shared rule): one rule at a time. The explorer on the left opens your draft
  (saved in this browser), a blank rule or an example. A Form / JSON switch
  edits the same rule either way: Form is a guided editor for inputs, steps
  and record types that shows each step's value or error as you type; JSON is
  the raw rule and inputs in editors. Switching converts the rule, so nothing
  is lost. **Save as draft** copies an example or a shared rule into your
  draft. `#build` opens your draft in Form mode and `#build=...` a shared rule
  in Form mode (both from before the two views were merged).
* **Use in your app** (`#use`, `#use/<lang>`, `#use/<lang>/<section>`): install
  steps and a few programs (load and evaluate, your own functions, errors,
  validate, compile for micro-jet) with a JavaScript / Python / C++ / C# / Rust / Kotlin / Swift / Dart picker. Every language does the
  same thing; the choice is remembered.
* **micro-jet** (`#micro`, `#micro/<lang>`, `#micro/<lang>/<section>`): Jet on
  microcontrollers. An overview with the "two ways onto the device" diagram
  (`docs/assets/micro-bytecode.svg`, which the Bytecode guide shows too), install,
  choosing between a fixed buffer and a memory pool, programs in C++ and C (from
  `demo/micro/`, built and run by CI, using the same rules as Use in your app),
  **Compile to bytecode** (`#micro/bytecode`: pick or edit a rule and a preset,
  and the page compiles it with `dist/js/bytecode.js`, inlined as `JetBytecode`,
  and shows the bytes, their tables, a download, a C array, and the `jet-cli`
  command and `jet.target.json` that write the same bytes), and the presets with
  their flash sizes, for a device that loads JSON or only bytecode.
* **Reference** (`#reference`, `#reference/<function>`): every operator and
  function from `spec/jet.spec.json`, so a new spec entry shows up without
  touching the page.

Search (Ctrl K, ⌘K or `/`) looks through the docs, the reference and the
examples at once.

## Adding a docs page

Write the page in Markdown anywhere in the repository (guides live in
`docs/guide/`) and add it to a section in `demo/docs.json`:

```json
{ "id": "my-page", "file": "docs/guide/my-page.md", "label": "Short sidebar name" }
```

The page's `# Title` becomes its heading; `label` is optional. A file with
`"split": true` becomes one page per `##` section (that is how `SPEC.md` is
shown). Its `labels` give pages another title, and `move` puts pages in
another section of the menu; both name a page by its id. A paragraph such as `**Flow:** one → two → three`
becomes a row of numbered steps. Write links the way GitHub expects them: links to another docs file
or heading (`../../SPEC.md#6-errors`) become links inside the site, links to
other files in the repository go to GitHub at the matching tag, and
`#reference/...`, `#use`, `#sandbox`, `#examples` and `#build` open those views. The build
fails on a link to a missing file or heading.

A ```` ```json ```` block that holds a whole rule gets a **Try it** button. Put
a ```` ```json inputs ```` block right after it to choose its inputs (otherwise
the playground makes up a value for each required input), and mark a rule that
is meant to fail to load with ```` ```json load-error ````.
`demo/check-docs.mjs` loads every such rule, so a language change that breaks
the docs fails CI.

## Versions

`.github/workflows/pages.yml` runs `demo/build_site.py` after every Release
run. It builds `main` into `dev/`, every release tag that has the docs site
(`demo/docs.json`) into `vX.Y.Z/` with that tag's own `build.py`, and copies the
newest release to `latest/`. The root page forwards to `latest/` (or `dev/`
before the first such release) and keeps the `#hash`, so older links such as
`https://hansbinderup.github.io/jet/#shipping-fee` still work. The version
picker reads `versions.json` and opens the same page in another version; older
versions and `dev` show a banner that points to the latest release. The root
also has `jet-cli`'s install scripts, `install.sh` and `install.ps1`, from `main`.

To try it locally: `python3 demo/build_site.py --out /tmp/site/jet`, then
`python3 -m http.server -d /tmp/site` and open http://localhost:8000/jet/.

## Adding a runtime example

Add an entry to `scenarios` in `demo/runtimes/runtimes.json` (id, title,
summary, the rule files it reads, and what each language prints), then one
file per language: `<id>.js`, `<id>.py`, `<id>.cpp`, `<id>.cs` and `<id>.rs` (also listed as a
`[[bin]]` in `demo/runtimes/Cargo.toml`). Each is a
complete program that reads its rules from the current folder and imports the
runtime as a user would (`@jet-lang/runtime`, `jet_lang_runtime`, `<jet/jet.hpp>`,
`using Jet;` in a console app with implicit usings, `jet_lang_runtime`).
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
  "program": { "jet": "1", "inputs": {}, "steps": {}, "outputs": [] },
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
design system generator. The docs follow its "API developer portal" pattern:
a sidebar, a readable 760px text column, "On this page", search first, copyable
code, an interactive playground and a version switcher.
