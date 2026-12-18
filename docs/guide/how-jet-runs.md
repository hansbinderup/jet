# How Jet runs

Jet splits the work in two. **Loading** a rule reads its JSON and type checks
every step. **Evaluating** runs the loaded rule on a set of inputs. Loading is
the slow part, so do it once per rule and keep the result. Evaluating is the
fast part, so do it as often as you like.

![Load once, evaluate many: the server sends a rule, the app loads it once into a Program, then evaluates that Program on every call.](../assets/load-once.svg)

A typical setup looks like this:

1. Your server holds the rules, each with an id and a version.
2. The app downloads them at startup, or when the server says something
   changed, and loads each one into a `Program`.
3. The app keeps the programs in memory and evaluates them on every request,
   event or sensor reading.
4. When a new version arrives, the app loads it and swaps it in. If it fails
   to load, the old version keeps running.

## Load once

Loading parses the JSON, checks every name and type, and resolves every
operator up front. All mistakes in a rule surface here, as a load error with
the step, line and column, so they never show up halfway through an
evaluation.

|  | Load | Evaluate |
|---|---|---|
| **What it does** | Parse, type check, prepare the steps | Run the steps on the inputs |
| **How often** | Once per rule version | Every call |
| **Typical cost** | Tens to hundreds of microseconds | A few microseconds for a typical rule |
| **Fails with** | A load error: the rule is wrong | A runtime error: the inputs are wrong, or division by zero |

In the [benchmarks](../../README.md#performance), loading a rule costs about
20 to 200 times as much as evaluating it once, depending on the runtime. So a
rule that is loaded again for every call spends most of its time loading.

## Evaluate many times

A loaded `Program` holds no state between calls and never changes. Evaluating
only checks the inputs against their declared types and runs the steps: no
parsing and no type checking of the rule.

The same `Program` can serve any number of calls, so keep it next to the code
that uses it: in a field, a map, or a module variable.

## Keep programs in a cache

Key the cache by rule id, and store the version (or a hash of the JSON) next
to each program, so the app only reloads a rule when it actually changed. Load
the new version before you replace the old one: if it fails, report it and
keep running the version you have.

```js tab
import { Program, JetError } from "@jet-lang/runtime";

const rules = new Map();   // id -> { version, program }

// When the server sends a rule: load it once.
export function update(id, version, text) {
  if (rules.get(id)?.version === version) return;
  try {
    rules.set(id, { version, program: new Program(text) });
  } catch (e) {
    if (!(e instanceof JetError)) throw e;
    report(id, version, e.message);   // the old version keeps running
  }
}

// On every call: no parsing, no type checking.
export function run(id, inputs) {
  return rules.get(id).program.evaluate(inputs);
}
```

```python tab
from jet_runtime import Program, JetError

rules: dict[str, tuple[str, Program]] = {}   # id -> (version, program)

# When the server sends a rule: load it once.
def update(rule_id: str, version: str, text: str) -> None:
    if rule_id in rules and rules[rule_id][0] == version:
        return
    try:
        rules[rule_id] = (version, Program(text))
    except JetError as e:
        report(rule_id, version, str(e))   # the old version keeps running

# On every call: no parsing, no type checking.
def run(rule_id: str, inputs: dict) -> dict:
    return rules[rule_id][1].evaluate(inputs)
```

```cpp tab
#include <jet/jet.hpp>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>

class RuleCache {
public:
    // When the server sends a rule: load it once, outside the lock.
    void update(const std::string& id, const std::string& version, const std::string& text) {
        if (auto cur = find(id); cur && cur->version == version) return;
        try {
            auto entry = std::make_shared<const Entry>(version, jet::Program::parse(text));
            std::lock_guard lock(mutex_);
            rules_[id] = std::move(entry);
        } catch (const jet::Error& e) {
            report(id, version, e.what());   // the old version keeps running
        }
    }

    // On every call: no parsing, no type checking. Safe from any thread.
    nlohmann::json run(const std::string& id, const nlohmann::json& inputs) const {
        auto entry = find(id);
        if (!entry) throw std::out_of_range("no rule named " + id);
        return entry->program.evaluate(inputs);
    }

private:
    struct Entry {
        Entry(std::string v, jet::Program p) : version(std::move(v)), program(std::move(p)) {}
        std::string version;
        jet::Program program;
    };

    std::shared_ptr<const Entry> find(const std::string& id) const {
        std::lock_guard lock(mutex_);
        auto it = rules_.find(id);
        return it == rules_.end() ? nullptr : it->second;
    }

    mutable std::mutex mutex_;
    std::map<std::string, std::shared_ptr<const Entry>> rules_;
};
```

```csharp tab
using System.Collections.Concurrent;
using System.Text.Json.Nodes;
using Jet;

public class RuleCache
{
    private readonly ConcurrentDictionary<string, (string Version, JetProgram Program)> _rules = new();

    // When the server sends a rule: load it once.
    public void Update(string id, string version, string text)
    {
        if (_rules.TryGetValue(id, out var cur) && cur.Version == version) return;
        try
        {
            _rules[id] = (version, new JetProgram(text));
        }
        catch (JetException e)
        {
            Report(id, version, e.Message);   // the old version keeps running
        }
    }

    // On every call: no parsing, no type checking. Safe from any thread.
    public JsonObject Run(string id, JsonObject inputs) => _rules[id].Program.Evaluate(inputs);
}
```

```rust tab
use jet_lang_runtime::{JetRuntimeError, Program};
use serde_json::{Map, Value};
use std::collections::HashMap;
use std::sync::{Arc, RwLock};

#[derive(Default)]
pub struct RuleCache {
    rules: RwLock<HashMap<String, (String, Arc<Program>)>>,   // id -> (version, program)
}

impl RuleCache {
    /// When the server sends a rule: load it once, outside the lock.
    pub fn update(&self, id: &str, version: &str, text: &str) {
        if self.rules.read().unwrap().get(id).is_some_and(|(v, _)| v == version) {
            return;
        }
        match Program::new(text) {
            Ok(program) => {
                self.rules.write().unwrap().insert(id.into(), (version.into(), Arc::new(program)));
            }
            Err(e) => report(id, version, &e.message),   // the old version keeps running
        }
    }

    /// On every call: no parsing, no type checking. Safe from any thread.
    pub fn run(&self, id: &str, inputs: &Value) -> Result<Map<String, Value>, JetRuntimeError> {
        let program = self.rules.read().unwrap()[id].1.clone();   // a clone of the Arc, so the lock is released
        program.evaluate(inputs)
    }
}
```

## Check rules before they ship

Every runtime has a `validate` function that returns every problem in a rule
at once, with line, column and a "did you mean" hint. Run it where rules are
written or uploaded, such as an admin page or the server's upload endpoint,
so a broken rule is rejected before any device downloads it. See
[Use cases](use-cases.md#rule-editors-and-admin-pages) for an example.

The app should still handle a load error, because a rule can be valid on the
server and fail on a device. The usual causes are a rule that calls a host
function the app doesn't register, or a rule written for a newer version of
Jet.

## Threads

A loaded program never changes, so one instance can evaluate on many threads
at once in C++, .NET and Rust. The cache above only needs a lock around the
map, never around `evaluate`. JavaScript and Python apps load once per worker
or process.

## Common mistakes

- **Loading inside the request handler.** `new Program(text).evaluate(inputs)`
  on every request pays for the load each time. Load when the rule arrives.
- **Reloading when nothing changed.** Compare the version or a hash before
  you load. Polling the server is fine, loading on every poll is not.
- **Dropping the old program first.** Load the new version, then swap. If
  the new one fails, the app still has a working rule.
- **Ignoring load errors on the device.** Report them back with the rule id
  and version, so the person who wrote the rule finds out.
