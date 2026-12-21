/// Compile a Jet program to micro-jet bytecode (SPEC.md, Bytecode): load it, then write its
/// checked steps as instructions for micro-jet's stack machine. A device running micro-jet loads
/// the result with `microjet_load_bytecode` without parsing or type checking anything.
///
/// Fails like `Program::new` for a program that doesn't load, and with the code `unsupported`
/// for one micro-jet can't run: a `json` value, an operator or method micro-jet leaves out, or a
/// rule too large for 16-bit code offsets. For host functions or a smaller micro-jet build, use
/// `to_bytecode_with`.
#[cfg(feature = "bytecode")]
pub fn to_bytecode(source: &str) -> Result<Vec<u8>, JetError> {
    to_bytecode_with(source, &BytecodeOptions::default())
}

/// What `to_bytecode_with` compiles for. Both fields are optional:
///
/// ```ignore
/// to_bytecode_with(&source, &BytecodeOptions { target: Target::NUMERIC, ..Default::default() })?;
/// ```
#[cfg(feature = "bytecode")]
#[derive(Clone, Copy, Debug)]
pub struct BytecodeOptions<'a> {
    /// Host functions, as for `Program::with_functions`: register the ones the devices give,
    /// with the same signatures. They are matched on the device by name and signature and never
    /// called here. Default: none.
    pub functions: Option<&'a Functions>,
    /// The device's micro-jet build. Default: `Target::FULL`.
    pub target: Target,
}

#[cfg(feature = "bytecode")]
impl Default for BytecodeOptions<'_> {
    fn default() -> Self {
        BytecodeOptions { functions: None, target: Target::FULL }
    }
}

/// The features a micro-jet build has: its `MICROJET_*` flags, as its preset sets them or
/// overrides. `to_bytecode_with` refuses a rule that needs one the target leaves out, so the
/// device never sees bytecode it would refuse.
#[cfg(feature = "bytecode")]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Target {
    pub doubles: bool,
    pub strings: bool,
    pub lists: bool,
    pub dates: bool,
    pub host_functions: bool,
}

#[cfg(feature = "bytecode")]
impl Target {
    /// `MICROJET_PRESET_FULL`: everything.
    pub const FULL: Target = Target { doubles: true, strings: true, lists: true, dates: true, host_functions: true };
    /// `MICROJET_PRESET_NUMERIC`: bool, int, double, records, lists and host functions.
    pub const NUMERIC: Target = Target { doubles: true, strings: false, lists: true, dates: false, host_functions: true };
    /// `MICROJET_PRESET_MINIMAL`: bool, int and records.
    pub const MINIMAL: Target = Target { doubles: false, strings: false, lists: false, dates: false, host_functions: false };

    fn mask(&self) -> u8 {
        self.doubles as u8 | (self.strings as u8) << 1 | (self.lists as u8) << 2 | (self.dates as u8) << 3
    }
}

/// `to_bytecode` with options: host functions, and the micro-jet build to compile for. A rule
/// that needs a feature the target leaves out fails with `unsupported`, naming the feature.
#[cfg(feature = "bytecode")]
pub fn to_bytecode_with(source: &str, options: &BytecodeOptions) -> Result<Vec<u8>, JetError> {
    let none = Functions::new();
    let functions = options.functions.unwrap_or(&none);
    let target = &options.target;
    let program = Program::with_functions(source, functions)?;
    // Records are numbered in declaration order; the checked program keeps them by name.
    let value: Value = serde_json::from_str(source).map_err(|e| first_error(vec![json_problem(&e)]))?;
    let order: Vec<String> = value.get("types").and_then(Value::as_object).map(|o| o.keys().cloned().collect()).unwrap_or_default();
    bc::write(&program, &order, functions, target, bc::source_hash(source.as_bytes())).map_err(|m| JetError {
        message: m,
        code: "unsupported".into(),
        path: None,
        line: None,
        column: None,
        hint: None,
        problems: Vec::new(),
    })
}

#[cfg(feature = "bytecode")]
mod bc {
    use super::*;

    pub const FORMAT: u8 = 1;
    const LIST1: u32 = 0x10000;
    const NO_TYPE: u32 = 0xFFFF_FFFF;
    const FIRST_RECORD: u32 = 5;
    const T_BOOL: u32 = 1;
    const T_INT: u32 = 2;
    const T_DOUBLE: u32 = 3;
    const T_STRING: u32 = 4;

    // Instructions (SPEC.md, Bytecode): one byte, then operands.
    const I_RET: u8 = 0;
    const I_TRUE: u8 = 1;
    const I_FALSE: u8 = 2;
    const I_CONST_I: u8 = 3;
    const I_CONST_D: u8 = 4;
    const I_LOAD: u8 = 5;
    const I_STORE: u8 = 6;
    const I_JUMP: u8 = 7;
    const I_JUMP_IF_FALSE: u8 = 8;
    const I_AND: u8 = 9;
    const I_OR: u8 = 10;
    const I_TO_DOUBLE: u8 = 11;
    const I_CALL: u8 = 12;
    const I_NOP: u8 = 13;
    const I_FIELD: u8 = 14;
    const I_FIELD_REF: u8 = 15;
    const I_LIST: u8 = 16;
    const I_ITER_BEGIN: u8 = 17;
    const I_ITER_NEXT: u8 = 18;
    const I_ITER_STEP: u8 = 19;
    const I_ITER_END: u8 = 20;
    const I_CONST_S: u8 = 21;
    const I_HOST: u8 = 22;
    const I_STORE_FREE: u8 = 23;
    const I_STORE_MOVE: u8 = 24;

    // ITER_* kinds, sort orders and STORE_MOVE kinds.
    const IT_MAP: u8 = 0;
    const IT_FILTER: u8 = 1;
    const IT_ALL: u8 = 2;
    const IT_ANY: u8 = 3;
    const IT_COUNT: u8 = 4;
    const IT_SORT_BY: u8 = 5;
    const ORDER_DOUBLE: u8 = 0;
    const ORDER_INT: u8 = 1;
    const ORDER_STRING: u8 = 2;
    const MOVE_STRING: u8 = 0;
    const MOVE_LIST: u8 = 1;

    type B<T> = Result<T, String>;

    // Target's feature bits, as MICRO_OPS gives them.
    const FEATURES: [(&str, &str); 4] = [("doubles", "DOUBLES"), ("strings", "STRINGS"), ("lists", "LISTS"), ("dates", "DATES")];

    /// The features a value of type `t` needs.
    fn type_needs(t: u32) -> u8 {
        if t == NO_TYPE {
            return 0;
        }
        (base(t) == T_DOUBLE) as u8 | ((base(t) == T_STRING) as u8) << 1 | ((depth(t) > 0) as u8) << 2
    }

    /// Err naming the first feature in `needs` the target leaves out.
    fn need(have: u8, needs: u8) -> B<()> {
        match FEATURES.iter().enumerate().find(|(k, _)| needs & !have & (1 << k) != 0) {
            Some((_, (name, flag))) => Err(format!("the target has no {name} (MICROJET_{flag}), which this rule needs")),
            None => Ok(()),
        }
    }

    /// FNV-1a 64 of the rule's JSON text: the bytecode's source hash.
    pub fn source_hash(bytes: &[u8]) -> u64 {
        let mut h: u64 = 0xcbf2_9ce4_8422_2325;
        for &b in bytes {
            h = (h ^ b as u64).wrapping_mul(0x0000_0100_0000_01b3);
        }
        h
    }

    /// CRC-32 (IEEE, as zlib's crc32): the last four bytes of every bytecode file.
    fn crc32(bytes: &[u8]) -> u32 {
        let mut c = 0xFFFF_FFFFu32;
        for &b in bytes {
            c ^= b as u32;
            for _ in 0..8 {
                c = (c >> 1) ^ (0xEDB8_8320 & 0u32.wrapping_sub(c & 1));
            }
        }
        !c
    }

    fn depth(t: u32) -> u32 {
        t >> 16
    }
    fn base(t: u32) -> u32 {
        t & 0xFFFF
    }
    fn widens(from: u32, to: u32) -> bool {
        from != NO_TYPE && to != NO_TYPE && base(from) == T_INT && base(to) == T_DOUBLE
    }

    struct Rec {
        fields: Vec<(String, u32)>,
        offsets: Vec<u32>,
        size: u32,
        flat: Vec<u32>,
        height: u32,
    }

    struct Types {
        names: Vec<String>,
        recs: Vec<Rec>,
    }

    impl Types {
        /// A type's number: bool 1, int 2, double 3, string 4, records from 5 in declaration
        /// order, plus 0x10000 for each list around it; "?" (the item of an empty list) is 0.
        fn of(&self, t: &str) -> B<u32> {
            let mut s = t;
            let mut lists = 0;
            while let Some(inner) = s.strip_prefix("list<").and_then(|x| x.strip_suffix('>')) {
                s = inner;
                lists += 1;
            }
            let b = match s {
                "?" => 0,
                "bool" => T_BOOL,
                "int" => T_INT,
                "double" => T_DOUBLE,
                "string" => T_STRING,
                "json" => return Err("micro-jet does not support the type 'json'".into()),
                name => match self.names.iter().position(|n| n == name) {
                    Some(i) => FIRST_RECORD + i as u32,
                    None => return Err(format!("micro-jet does not support the type '{name}'")),
                },
            };
            Ok(b + lists * LIST1)
        }

        fn is_record(&self, t: u32) -> bool {
            depth(t) == 0 && base(t) >= FIRST_RECORD
        }

        fn rec(&self, t: u32) -> &Rec {
            &self.recs[(base(t) - FIRST_RECORD) as usize]
        }

        fn height(&self, t: u32) -> u32 {
            depth(t) + if base(t) >= FIRST_RECORD { self.recs[(base(t) - FIRST_RECORD) as usize].height } else { 0 }
        }
    }

    /// Lays the records out as micro-jet does: a record's fields in declaration order, one cell
    /// each, except that a record field takes the cells of that record inline.
    fn layout(program: &Program, order: &[String]) -> B<Types> {
        let mut types = Types { names: order.to_vec(), recs: Vec::new() };
        for name in order {
            let fields = program.records.get(name).ok_or_else(|| format!("unknown record '{name}'"))?;
            let mut fs = Vec::new();
            for f in fields {
                fs.push((f.name.clone(), types.of(&f.ty)?));
            }
            types.recs.push(Rec { fields: fs, offsets: Vec::new(), size: 0, flat: Vec::new(), height: 1 });
        }
        // Sizes in dependency order: a record only holds records that don't hold it (checked on load).
        let n = types.recs.len();
        let mut done = vec![false; n];
        while done.iter().any(|d| !d) {
            let mut progress = false;
            for k in 0..n {
                if done[k] {
                    continue;
                }
                let ready = types.recs[k].fields.iter().all(|&(_, t)| !types.is_record(t) || done[(base(t) - FIRST_RECORD) as usize]);
                if !ready {
                    continue;
                }
                let (mut offsets, mut flat) = (Vec::new(), Vec::new());
                for &(_, t) in &types.recs[k].fields {
                    offsets.push(flat.len() as u32);
                    if types.is_record(t) {
                        flat.extend_from_slice(&types.rec(t).flat);
                    } else {
                        flat.push(t);
                    }
                }
                if flat.len() > 0xFFFF {
                    return Err("micro-jet does not support records this large".into());
                }
                let r = &mut types.recs[k];
                r.size = flat.len() as u32;
                r.offsets = offsets;
                r.flat = flat;
                done[k] = true;
                progress = true;
            }
            if !progress {
                return Err("record cycle".into());
            }
        }
        // How deep each record's data can nest, lists included, capped at MAX_DEPTH.
        loop {
            let mut changed = false;
            for k in 0..n {
                for f in 0..types.recs[k].fields.len() {
                    let h = (1 + types.height(types.recs[k].fields[f].1)).min(MAX_DEPTH as u32);
                    if h > types.recs[k].height {
                        types.recs[k].height = h;
                        changed = true;
                    }
                }
            }
            if !changed {
                break;
            }
        }
        Ok(types)
    }

    /// Parameter `i` of an overload's signature, such as "list<T>, int -> T", as a type number;
    /// NO_TYPE for a type variable or a lambda.
    fn param_type(types: &Types, sig: &str, i: usize) -> u32 {
        let params = &sig[..sig.rfind("->").unwrap_or(sig.len())];
        let mut depth = 0;
        let mut start = 0;
        let mut k = 0;
        for (j, c) in params.char_indices().chain([(params.len(), ',')]) {
            match c {
                '<' => depth += 1,
                '>' => depth -= 1,
                ',' if depth == 0 => {
                    if k == i {
                        return types.of(params[start..j].trim()).unwrap_or(NO_TYPE);
                    }
                    k += 1;
                    start = j + 1;
                }
                _ => {}
            }
        }
        NO_TYPE
    }

    struct Gen<'a> {
        types: &'a Types,
        have: u8,
        host_functions: bool,
        code: Vec<u8>,
        height: i32,
        max_height: i32,
        first_lambda: usize,
        lambdas: usize,
        hosts: Vec<(String, String, Vec<u32>, u32)>,
        functions: &'a Functions,
    }

    impl Gen<'_> {
        fn grow(&mut self, by: i32) {
            self.height += by;
            self.max_height = self.max_height.max(self.height);
        }
        fn put(&mut self, bytes: &[u8]) {
            self.code.extend_from_slice(bytes);
        }
        fn u16(&mut self, ins: u8, v: usize) -> B<()> {
            if v > 0xFFFF {
                return Err("micro-jet does not support rules this large".into());
            }
            self.put(&[ins, v as u8, (v >> 8) as u8]);
            Ok(())
        }
        fn patch(&mut self, at: usize, v: usize) {
            self.code[at] = v as u8;
            self.code[at + 1] = (v >> 8) as u8;
        }
        /// Converts the value `offset` places below the top of the stack from `from` to `to`.
        fn widen(&mut self, from: u32, to: u32, offset: usize) {
            if widens(from, to) {
                self.put(&[I_TO_DOUBLE, offset as u8, (offset >> 8) as u8, depth(from) as u8]);
            }
        }

        /// A string literal: stored in the code, 8-byte aligned, behind a CONST_S that skips it.
        fn string(&mut self, s: &str) -> B<()> {
            let blob = (self.code.len() + 5 + 7) & !7;
            let next = blob + 8 + s.len() + 1;
            if next > 0xFFFF {
                return Err("micro-jet does not support rules this large".into());
            }
            self.put(&[I_CONST_S, blob as u8, (blob >> 8) as u8, next as u8, (next >> 8) as u8]);
            self.code.resize(blob, 0);
            self.put(&(s.len() as i64).to_le_bytes());
            self.put(s.as_bytes());
            self.put(&[0]);
            Ok(())
        }

        /// Writes the code of one checked expression; returns its type.
        fn expr(&mut self, n: &TNode) -> B<u32> {
            let t = if n.t == "fn" { NO_TYPE } else { self.types.of(&n.t)? };
            need(self.have, type_needs(t))?;
            match &n.k {
                N::Lit(v) => {
                    match v {
                        V::Bool(b) => self.put(&[if *b { I_TRUE } else { I_FALSE }]),
                        V::Int(i) => {
                            self.put(&[I_CONST_I]);
                            self.put(&i.to_le_bytes());
                        }
                        V::Double(d) => {
                            self.put(&[I_CONST_D]);
                            self.put(&d.to_le_bytes());
                        }
                        V::Str(s) => self.string(s)?,
                        _ => return Err("micro-jet does not support this literal".into()),
                    }
                    self.grow(1);
                }
                N::List(items) => {
                    let el = if depth(t) > 0 { t - LIST1 } else { 0 };
                    let mut ts = Vec::new();
                    for x in items {
                        ts.push(self.expr(x)?);
                    }
                    let count = items.len();
                    for (j, &it) in ts.iter().enumerate() {
                        self.widen(it, el, count - 1 - j);
                    }
                    self.u16(I_LIST, count)?;
                    self.grow(1 - count as i32);
                }
                N::Global(slot) => {
                    self.u16(I_LOAD, *slot)?;
                    self.grow(1);
                }
                N::Local(slot) => {
                    self.lambdas = self.lambdas.max(slot + 1);
                    self.u16(I_LOAD, self.first_lambda + slot)?;
                    self.grow(1);
                }
                N::Field(obj, i) => {
                    let rt = self.expr(obj)?;
                    let rec = self.types.rec(rt);
                    let (offset, ft) = (rec.offsets[*i], rec.fields[*i].1);
                    self.u16(if self.types.is_record(ft) { I_FIELD_REF } else { I_FIELD }, offset as usize)?;
                }
                N::Cond(c, x, y) => {
                    self.expr(c)?;
                    let jf = self.code.len();
                    self.u16(I_JUMP_IF_FALSE, 0)?;
                    self.grow(-1);
                    let h = self.height;
                    let xt = self.expr(x)?;
                    // room to convert the then-branch, if the else-branch says so
                    let reserve = self.code.len();
                    self.put(&[I_NOP; 4]);
                    let j = self.code.len();
                    self.u16(I_JUMP, 0)?;
                    let here = self.code.len();
                    self.patch(jf + 1, here);
                    self.height = h;
                    let yt = self.expr(y)?;
                    if widens(xt, t) {
                        self.code[reserve..reserve + 4].copy_from_slice(&[I_TO_DOUBLE, 0, 0, depth(xt) as u8]);
                    }
                    self.widen(yt, t, 0);
                    let end = self.code.len();
                    self.patch(j + 1, end);
                }
                N::Op(op, args) => self.op(*op, args, t)?,
                N::Custom(call) => self.host(call)?,
                N::Lambda(..) => return Err("micro-jet does not support this lambda".into()),
            }
            Ok(t)
        }

        fn op(&mut self, op: Op, args: &[TNode], t: u32) -> B<()> {
            if op == Op::logical_and || op == Op::logical_or {
                // && and ||: skip the right side when the left decides
                self.expr(&args[0])?;
                let at = self.code.len();
                self.u16(if op == Op::logical_and { I_AND } else { I_OR }, 0)?;
                self.grow(-1);
                self.expr(&args[1])?;
                let end = self.code.len();
                self.patch(at + 1, end);
                self.grow(0);
                return Ok(());
            }
            let Some(&(_, id, sig, join, needs)) = MICRO_OPS.iter().find(|e| e.0 == op) else {
                return Err(format!("micro-jet does not support '{op:?}'"));
            };
            need(self.have, needs)?;
            if let Some(N::Lambda(slot, body)) = args.get(1).map(|a| &a.k) {
                // A lambda call is a loop over the list (SPEC.md, Bytecode).
                let it = match op {
                    Op::map => IT_MAP,
                    Op::filter => IT_FILTER,
                    Op::all => IT_ALL,
                    Op::any => IT_ANY,
                    Op::count => IT_COUNT,
                    Op::sort_by => IT_SORT_BY,
                    _ => return Err(format!("micro-jet does not support '{op:?}'")),
                };
                self.expr(&args[0])?;
                self.put(&[I_ITER_BEGIN, it]);
                self.grow(2);
                self.lambdas = self.lambdas.max(slot + 1);
                let top = self.code.len();
                self.u16(I_ITER_NEXT, self.first_lambda + slot)?;
                self.put(&[0, 0]);
                let bt = self.expr(body)?;
                self.put(&[I_ITER_STEP, it, top as u8, (top >> 8) as u8]);
                self.grow(-1);
                let end = self.code.len();
                self.patch(top + 3, end);
                let order = match base(bt) {
                    T_INT => ORDER_INT,
                    T_STRING => ORDER_STRING,
                    _ => ORDER_DOUBLE,
                };
                self.put(&[I_ITER_END, it, order]);
                self.grow(-2);
                return Ok(());
            }
            let mut ts = Vec::new();
            for a in args {
                ts.push(self.expr(a)?);
            }
            let argc = args.len();
            for (k, &at) in ts.iter().enumerate() {
                let want = if join { t } else { param_type(self.types, sig, k) };
                self.widen(at, want, argc - 1 - k);
            }
            self.put(&[I_CALL, id as u8, (id >> 8) as u8, argc as u8]);
            self.grow(1 - argc as i32);
            Ok(())
        }

        fn host(&mut self, call: &CustomCall) -> B<()> {
            if !self.host_functions {
                return Err(format!(
                    "the target has no host functions (MICROJET_HOST_FUNCTIONS), which this rule needs for '{}'",
                    call.name
                ));
            }
            let index = match self.hosts.iter().position(|h| h.0 == call.name) {
                Some(i) => i,
                None => {
                    let sig = self.functions.list.iter().find(|f| f.0 == call.name).map(|f| f.1.clone()).unwrap_or_default();
                    let params = call.params.iter().map(|p| self.types.of(p)).collect::<B<Vec<u32>>>()?;
                    let ret = self.types.of(&call.ret)?;
                    for &t in params.iter().chain([&ret]) {
                        need(self.have, type_needs(t))?;
                    }
                    self.hosts.push((call.name.clone(), sig, params, ret));
                    self.hosts.len() - 1
                }
            };
            let mut ts = Vec::new();
            for a in &call.args {
                ts.push(self.expr(a)?);
            }
            let argc = call.args.len();
            for (k, &at) in ts.iter().enumerate() {
                let want = self.hosts[index].2[k];
                self.widen(at, want, argc - 1 - k);
            }
            self.put(&[I_HOST, index as u8, (index >> 8) as u8, argc as u8]);
            self.grow(1 - argc as i32);
            Ok(())
        }
    }

    struct W(Vec<u8>);
    impl W {
        fn u(&mut self, v: u64, bytes: usize) {
            self.0.extend_from_slice(&v.to_le_bytes()[..bytes]);
        }
        fn s(&mut self, s: &str) {
            self.u(s.len() as u64, 2);
            self.0.extend_from_slice(s.as_bytes());
        }
    }

    pub fn write(program: &Program, order: &[String], functions: &Functions, target: &Target, hash: u64) -> B<Vec<u8>> {
        let types = layout(program, order)?;
        let have = target.mask();
        for r in &types.recs {
            for &(_, t) in &r.fields {
                need(have, type_needs(t))?;
            }
        }
        let n_inputs = program.inputs.len();
        let n_steps = program.steps.len();
        let mut g = Gen {
            types: &types,
            have,
            host_functions: target.host_functions,
            code: Vec::new(),
            height: 0,
            max_height: 0,
            first_lambda: n_inputs + n_steps,
            lambdas: 0,
            hosts: Vec::new(),
            functions,
        };

        // Input defaults first, each ending in STORE and RET; then the steps, in dependency order.
        let mut inputs = Vec::new();
        for (slot, inp) in program.inputs.iter().enumerate() {
            let t = types.of(&inp.ty)?;
            need(have, type_needs(t))?;
            let mut default_pc = NO_TYPE;
            if let Some(f) = &inp.fallback {
                default_pc = g.code.len() as u32;
                g.height = 0;
                let ft = g.expr(f)?;
                g.widen(ft, t, 0);
                g.u16(I_STORE, slot)?;
                g.put(&[I_RET]);
            }
            inputs.push((inp.name.clone(), t, slot, default_pc));
        }
        let main_pc = g.code.len();
        g.height = 0;
        let mut step_types = Vec::new();
        for (j, s) in program.steps.iter().enumerate() {
            let t = g.expr(s)?;
            if depth(t) > 0 && base(t) == 0 {
                return Err("cannot infer the element type of '[]' here".into());
            }
            // A step that ends in a bool, int or double holds no memory, so what it made on the
            // way can go; one that ends in a string or a list of those is one block, moved down.
            let kind = if depth(t) == 1 { base(t - LIST1) } else { base(t) };
            let scalar = (T_BOOL..=T_DOUBLE).contains(&kind) && depth(t) <= 1;
            let slot = n_inputs + j;
            if depth(t) == 0 && scalar {
                g.u16(I_STORE_FREE, slot)?;
            } else if (depth(t) == 0 && kind == T_STRING) || (depth(t) == 1 && scalar) {
                g.u16(I_STORE_MOVE, slot)?;
                g.put(&[if depth(t) > 0 { MOVE_LIST } else { MOVE_STRING }]);
            } else {
                g.u16(I_STORE, slot)?;
            }
            g.height = 0;
            step_types.push(t);
        }
        g.put(&[I_RET]);
        if g.code.len() > 0xFFFF {
            return Err("micro-jet does not support rules this large".into());
        }
        let n_slots = n_inputs + n_steps + g.lambdas;
        let slot_type = |slot: usize| if slot < n_inputs { inputs[slot].1 } else { step_types[slot - n_inputs] };
        if n_slots > 0xFFFF || g.max_height > 0xFFFF || types.recs.len() > 0xFFFF || n_inputs > 0xFFFF || program.outputs.len() > 0xFFFF {
            return Err("this rule is too large for bytecode".into());
        }

        let mut w = W(Vec::new());
        w.0.extend_from_slice(b"JETB");
        w.u(FORMAT as u64, 1);
        w.u(0, 1); // the code's address mod 8 when compiled: string literals are aligned to it
        w.u(0, 2);
        w.u(MICRO_OPS_HASH as u64, 4);
        w.u(hash, 8);
        w.u(VERSION.len() as u64, 1);
        w.0.extend_from_slice(VERSION.as_bytes());
        w.u(types.recs.len() as u64, 2);
        w.u(n_inputs as u64, 2);
        w.u(program.outputs.len() as u64, 2);
        w.u(n_slots as u64, 2);
        w.u(g.max_height as u64, 2);
        w.u(main_pc as u64, 4);
        w.u(g.code.len() as u64, 4);
        for (name, r) in types.names.iter().zip(&types.recs) {
            w.s(name);
            w.u(r.fields.len() as u64, 2);
            w.u(r.size as u64, 2);
            w.u(r.height as u64, 1);
            for ((f, t), off) in r.fields.iter().zip(&r.offsets) {
                w.s(f);
                w.u(*t as u64, 4);
                w.u(*off as u64, 2);
            }
            for t in &r.flat {
                w.u(*t as u64, 4);
            }
        }
        for (name, t, slot, default_pc) in &inputs {
            w.s(name);
            w.u(*t as u64, 4);
            w.u(*slot as u64, 2);
            w.u(*default_pc as u64, 4);
        }
        for o in &program.outputs {
            w.s(&o.name);
            w.u(slot_type(o.slot) as u64, 4);
            w.u(o.slot as u64, 2);
        }
        w.u(g.hosts.len() as u64, 2);
        for (name, sig, params, ret) in &g.hosts {
            w.s(name);
            w.s(sig);
            w.u(params.len() as u64, 1);
            for p in params {
                w.u(*p as u64, 4);
            }
            w.u(*ret as u64, 4);
        }
        w.0.extend_from_slice(&g.code);
        let crc = crc32(&w.0);
        w.u(crc as u64, 4);
        Ok(w.0)
    }
}
