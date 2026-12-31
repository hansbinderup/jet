# jet-lang-runtime

The Python runtime for [Jet](https://github.com/hansbinderup/jet): readable,
CEL-like rules written in JSON, loaded and type-checked at runtime. One module,
standard library only, with type hints. Python 3.10+.

```sh
pip install jet-lang-runtime     # pip
uv add jet-lang-runtime          # uv, in a uv project
uv pip install jet-lang-runtime  # uv, in any virtual environment
```

```python
from jet_lang_runtime import Program

rules = Program({   # raises JetError if the rule is broken
    "jet": "1",
    "inputs": {"total": "double", "is_member": "bool = false"},
    "steps": {"fee": "if is_member || total >= 500 then 0 else 39"},
    "outputs": ["fee"],
})

rules.evaluate({"total": 120})   # {'fee': 39}, or raises JetRuntimeError on bad inputs
```

Both calls can raise. The guide's
[Errors](https://github.com/hansbinderup/jet/blob/main/docs/languages/python.md#errors)
section shows how to catch them.

- [Python guide](https://github.com/hansbinderup/jet/blob/main/docs/languages/python.md)
- [Language reference](https://github.com/hansbinderup/jet/blob/main/SPEC.md)
- [Try it in the browser](https://hansbinderup.github.io/jet/#sandbox)

This module is generated from the Jet repository; report issues and send
changes there.
