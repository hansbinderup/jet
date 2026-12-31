# Changelog

## [1.0.1](https://github.com/hansbinderup/jet/compare/v1.0.0...v1.0.1) (2026-12-31)


### Documentation

* **dart:** move the Flutter demo to 1.0.0 ([d36ad60](https://github.com/hansbinderup/jet/commit/d36ad603f4e3f96067735da2b258b31d598e9325))

## [1.0.0](https://github.com/hansbinderup/jet/compare/v0.8.0...v1.0.0) (2026-12-31)


### ⚠ BREAKING CHANGES

* **python:** write `from jet_lang_runtime import Program` instead of `from jet_runtime import Program`, and `jet_lang_runtime.bytecode` for the bytecode compiler. The file on the release is jet_lang_runtime.py.
* **c-micro:** micro-jet's getters return MICROJET_ERR_NOT_EVALUATED, not MICROJET_ERR_LOAD, when there are no outputs to read. microjet_eval returns MICROJET_ERR_MISSING_INPUT if a record input has fields that were never set.
* **cli:** jet-cli build fails for two rules with the same file name and one "out" folder. jet-cli compile uses the jet.target.json in the current folder: name another one with --target.
* **cpp:** jet::JsonReader is now internal: use jet::Json::parse. Code can no longer declare Jet's classes itself, as in namespace jet { class Program; }: include jet.hpp instead.
* The internal offset pos (Pos) is gone from the errors of JavaScript, Python, C++ and C#; use line and column. In JavaScript, Python and C#, an error's problems are plain problems, as validate() returns them, instead of errors. Apps can no longer create a JetException in C#.
* In Rust, Problem, JetError and Target are non_exhaustive: start from a preset and set its fields. In C#, Problem and JetTarget have properties instead of constructor parameters, as in JetTarget.Full with { Strings = false }. In Kotlin, JetProblem and JetTarget are no longer data classes, and a target of your own comes from toBuilder().
* null, and, or, not and let are reserved. A rule that names an input, step, type or lambda parameter with one of them no longer loads, and a host function can't be registered under one of them.
* "jet": "0.1" in a rule is an error; change it to "1". Bytecode has to be compiled again.
* host functions are passed as a Functions (JavaScript, Python) or JetFunctions (C#, Kotlin, Swift, Dart) object, filled with add, not as a map; JetFunction is gone. Rust adds them with Functions::builder() and one build()?, and Functions::add throws jet::Error in C++.

### Features

* **c-micro:** errors for half-set records and outputs read too early ([73a23cf](https://github.com/hansbinderup/jet/commit/73a23cf036451e2fd46d5d266497195cd81e5bee))
* **cli:** catch two files that would surprise the device ([29bbbb7](https://github.com/hansbinderup/jet/commit/29bbbb7c873e21000c677c4b0831dfb5e5377454))
* **cli:** publish the JSON schemas at a fixed address for 1.x ([5b8e711](https://github.com/hansbinderup/jet/commit/5b8e7116692c270c8a833a219b993d1c5aa35024))
* **cpp:** find_package accepts any 1.x release from the one asked for ([35ac298](https://github.com/hansbinderup/jet/commit/35ac2987125b9b671e1a97825c39c0fca2e8a693))
* **cpp:** hide the JSON parser and version the namespace ([c1fd5cc](https://github.com/hansbinderup/jet/commit/c1fd5cc7369d1644ac039e8fb875ce6cdf8ff193))
* give load errors the same shape in every runtime ([5b20f8d](https://github.com/hansbinderup/jet/commit/5b20f8dea54b1f93dae0394796e2d9d2a3549ed8))
* leave room for new fields in the Rust, C# and Kotlin types ([d9b1131](https://github.com/hansbinderup/jet/commit/d9b1131041b5727ae557006233e0e7cffae6e354))
* make "1" the language version of rules ([f807b5f](https://github.com/hansbinderup/jet/commit/f807b5f6298ff7b0ae2fe4053baf97421dc9dc1b))
* **python:** import the package as jet_lang_runtime ([038447f](https://github.com/hansbinderup/jet/commit/038447fe25a34ad777b228b9f2724055f070a0db))
* report a bad host function when it is registered ([61352a0](https://github.com/hansbinderup/jet/commit/61352a040a6a1e26d6b08a0b3595e2c07fa95590))
* reserve null, and, or, not and let ([643e789](https://github.com/hansbinderup/jet/commit/643e789900624085cb10ab15d03e23223a2e76a8))
* **sandbox:** older-version notice in every view, and a Dates group ([b0713b9](https://github.com/hansbinderup/jet/commit/b0713b91da067d98245bf247414879d561f7a2fd))


### Bug fixes

* **c-micro:** keep the inputs before a wrong one valid ([cba28dc](https://github.com/hansbinderup/jet/commit/cba28dcba0a0e6d996ffa7110d9f10766ed6a166))
* **c-micro:** never use a host function's result that was cut off ([19dcdfe](https://github.com/hansbinderup/jet/commit/19dcdfec96a29e20a2afc59d8d071ac1f53301bb))
* **dart:** put list&lt;double&gt; in backticks in a doc comment ([dbc45fe](https://github.com/hansbinderup/jet/commit/dbc45fe403c798adfbe5bd24b06b4e69658aba92))
* **kotlin:** the sign of pow() for -0.0 and -infinity with a huge exponent ([3716e10](https://github.com/hansbinderup/jet/commit/3716e101c5937115ea37ef4205d3a7af0cc3d442))


### Documentation

* bring the language overview and a few guide details up to date ([e98a3a1](https://github.com/hansbinderup/jet/commit/e98a3a1e761c202329fcd6f43ecc4a60bc31b5bb))
* **dart:** use the pub.dev package in the Flutter demo ([3008d4b](https://github.com/hansbinderup/jet/commit/3008d4bd5c291d57e364e027e691d69e8f13e2b9))
* describe the "description" key ([118974a](https://github.com/hansbinderup/jet/commit/118974ac6a6540c3c794aa74ec7aaac86fc4fc4f))
* link "Try it" in the READMEs to the sandbox ([f3aad20](https://github.com/hansbinderup/jet/commit/f3aad2000930e5694d651e46c8937b3b7c942f6f))
* link every runtime's package, and count pub.dev downloads ([c846d24](https://github.com/hansbinderup/jet/commit/c846d24a5a3293591ec2a9be129ef45baaa8dd59))
* make the site easier to read on phones and by keyboard ([f70a5a8](https://github.com/hansbinderup/jet/commit/f70a5a8d9b62a62fc70b2a6da09e937caf103dcb))
* promise that error codes stay the same in 1.x ([df55faa](https://github.com/hansbinderup/jet/commit/df55faab43cdb85749c29c5879aad090dd3eccef))
* replace dense paragraphs with tables, lists and notes ([1d2ffd1](https://github.com/hansbinderup/jet/commit/1d2ffd15c74820d495bc251a04db1feaaf99c509))
* say what min(), max() and clamp() give for 0.0 and -0.0 in lists too ([809479a](https://github.com/hansbinderup/jet/commit/809479a50bf70b022dd8a5457531e3f330cccb88))
* shorten every section, with diagrams and tables for the dense ones ([7c7797a](https://github.com/hansbinderup/jet/commit/7c7797a24f6c87509d2d650979df23f31f2b120b))
* shorten the README and give the site a Performance page ([12a2640](https://github.com/hansbinderup/jet/commit/12a2640a421aa6be0c54220828fd304052d2c41f))
* **spec:** list % for doubles, and what nan and infinity become in JSON ([d6ed19f](https://github.com/hansbinderup/jet/commit/d6ed19f62fa09323c899dc62076b36521fb4b4c9))


### Chores

* make the next release 1.0.0 ([78ecfa2](https://github.com/hansbinderup/jet/commit/78ecfa2d7d4cdd2ae534aeb837967369104059d5))

## [0.8.0](https://github.com/hansbinderup/jet/compare/v0.7.0...v0.8.0) (2026-12-30)


### ⚠ BREAKING CHANGES

* **cpp:** Program::evaluate_text returns a std::string of JSON instead of a parsed object.
* **rust:** the Rust API takes and returns Json and Object where it had serde_json's Value and Map: Program::from_value, validate_value, evaluate and host functions. evaluate_str is evaluate_text now and returns JSON text. JSON may nest 512 levels deep.
* **cpp:** the C++ API takes and returns jet::Json where it had nlohmann::json: Program, validate, evaluate and host functions. input_names() returns by value, outputs keep the order they are declared in, and JSON nested deeper than 512 levels is refused.

### Features

* **cli:** one-line install scripts for jet-cli ([1c8b25c](https://github.com/hansbinderup/jet/commit/1c8b25c45438ad77a014da296b50964ba95ecab1))
* **cli:** ready-made jet-cli for Linux, macOS and Windows ([a5e231d](https://github.com/hansbinderup/jet/commit/a5e231d85000bc0a93259932bf400fc06221bbe5))
* **cli:** run and test rules with jet-cli ([cd8e667](https://github.com/hansbinderup/jet/commit/cd8e6676837f3b31126e3aa5ff8b06c5ed37a2af))
* **cli:** signed proof of origin and checksums for the downloads ([21afb5a](https://github.com/hansbinderup/jet/commit/21afb5a5b905ca0dec87f11ced1da7a8d5de3126))
* **cpp:** read and write JSON without nlohmann/json ([bf0c260](https://github.com/hansbinderup/jet/commit/bf0c2607920216ec85f91e2e3feed1e9d0652a45))
* **cpp:** return JSON text from evaluate_text ([22cb9d4](https://github.com/hansbinderup/jet/commit/22cb9d402b478ea2809d884468d370ebd1236c68))
* **dart:** add a Dart runtime for Flutter ([cbfa02c](https://github.com/hansbinderup/jet/commit/cbfa02cd3411bc60db0a4aefa765083c1be5108b))
* input and output names and inputs as JSON text in every language ([6f4e27e](https://github.com/hansbinderup/jet/commit/6f4e27e0187a42cd324c37e3c78f9cadaad0bd07))
* **kotlin:** a Kotlin runtime for Android and the JVM ([05f9d0a](https://github.com/hansbinderup/jet/commit/05f9d0a7fcc497d400420c9ef891479f8092bf94))
* **kotlin:** package the runtime for Maven Central ([b665c0f](https://github.com/hansbinderup/jet/commit/b665c0f48fb6f129ab6af6f443b9e1772142e36e))
* **rust:** read and write JSON without serde_json ([2d50145](https://github.com/hansbinderup/jet/commit/2d501459c240cfaec53c122968827b5e8541a81a))
* **swift:** a Swift runtime for iOS, macOS and Linux ([2e50416](https://github.com/hansbinderup/jet/commit/2e50416088f7619cfd66f60c5bb3487336b36edd))


### Bug fixes

* a space character other than plain whitespace is an error everywhere ([1e46afd](https://github.com/hansbinderup/jet/commit/1e46afd16cacd30975430567cef606d4bb0baffc))
* **c-micro:** pow and avg of large ints ([7ad95b1](https://github.com/hansbinderup/jet/commit/7ad95b1bfd9133c37c33150d692799a4439b7021))
* **c-micro:** sort ints past 2^53 exactly, and accept an unused lambda parameter with the step's name ([e804dc8](https://github.com/hansbinderup/jet/commit/e804dc8780ce3d2be9055ee4b82ddac41b803089))
* **c-micro:** write -0 as -0.0 in JSON ([70d2345](https://github.com/hansbinderup/jet/commit/70d2345f90e9ddd45cd2a7bf1f88dd94610dcfbd))
* **cpp:** pow and avg of large ints, and the first problem of a call without arguments ([2c0dba2](https://github.com/hansbinderup/jet/commit/2c0dba2bbd883f6d8a09ded3394cf2d15cac92c5))
* **cpp:** sort ints past 2^53 exactly, and hints for names that aren't ASCII ([cd80ff2](https://github.com/hansbinderup/jet/commit/cd80ff27651509085df449b86d4de3c2bf86b9e4))
* **csharp:** keep whole doubles past 2^53 and -0 exact as JSON ([dbc5227](https://github.com/hansbinderup/jet/commit/dbc5227df2aeffd80d49e33d430f339d447e4515))
* **csharp:** refuse int('-9223372036854775808') with the right error ([2cdb022](https://github.com/hansbinderup/jet/commit/2cdb0226034fb3942784a9fe34957c69df551392))
* **dart:** compare large ints with doubles as doubles ([7db949b](https://github.com/hansbinderup/jet/commit/7db949bd98bb9c0c64a087993f089743dfbfeaf0))
* **dart:** let release-please update only the version in pubspec.yaml ([ff69f9f](https://github.com/hansbinderup/jet/commit/ff69f9f627646b0904793bac87712ccd63150dc7))
* error columns count characters in every runtime ([9b92b69](https://github.com/hansbinderup/jet/commit/9b92b69a773113438820ba3480a93c600cc22ebc))
* give the first of 0 and -0 in min(), max() and clamp() everywhere ([fe2591b](https://github.com/hansbinderup/jet/commit/fe2591be3166e5b3b92c66982c370efddc8b9e80))
* **js:** keep -0 in distinct() ([a5babb6](https://github.com/hansbinderup/jet/commit/a5babb61a44549dd57799a63978113c959822c2f))
* **js:** report the first problem in a list, and an overflow in avg of ints ([3f58fe9](https://github.com/hansbinderup/jet/commit/3f58fe9222a4d8accb610dca6872678894c8504d))
* **kotlin:** round ties to even in string() ([dbfe2e2](https://github.com/hansbinderup/jet/commit/dbfe2e2861f62efc6c0c9ebd7aa3a68232979add))
* **micro:** read numbers of 64 characters or more ([0e6df6f](https://github.com/hansbinderup/jet/commit/0e6df6f32b17d6bcf613910e96bebce66a6a14c1))
* one order in sort_by for ints past 2^53 among doubles in Rust and Kotlin ([8a69eba](https://github.com/hansbinderup/jet/commit/8a69eba077c68b49dec0a0133f84ae1dbafee68b))
* pow of doubles gives nan for the same arguments in C++ and micro-jet ([6250794](https://github.com/hansbinderup/jet/commit/62507944725103b2a3f41763f2ef7dd4e4694825))
* **python:** compare large ints with doubles as doubles, and report the first problem in a list ([071495e](https://github.com/hansbinderup/jet/commit/071495e9e73611ca5ef5c20ff167f6b272607bc8))
* **python:** give host functions a float for a double parameter ([cfa9984](https://github.com/hansbinderup/jet/commit/cfa99845633785104c0eac61bee172230984f9af))
* **python:** no OverflowError for an input too large for a double ([df0f3f6](https://github.com/hansbinderup/jet/commit/df0f3f6ae4b8f8bfa810e817f2f6df0a7f800637))
* refuse an int input just below 64 bits in C# and Dart ([15c2604](https://github.com/hansbinderup/jet/commit/15c2604f55ddb9183cb6f33f0730d7c4ca3bc94f))
* **rust:** pass NaN and infinity to host functions, and round ties to even in string() ([7500475](https://github.com/hansbinderup/jet/commit/75004757ceeb263654c87b7991f627de846c59dc))
* **rust:** show a NUL character in an invalid escape's message ([0280634](https://github.com/hansbinderup/jet/commit/0280634c591051dea751e11352189eff54c34321))
* **sandbox:** show every language in Use in your app on a phone ([353cfeb](https://github.com/hansbinderup/jet/commit/353cfeb15ab18406839dbf9ba5466640519c9dee))
* sort by doubles when sort_by's lambda gives a double ([8e788ef](https://github.com/hansbinderup/jet/commit/8e788ef4a4d69bbcb83f630aa4a02d9b033b6544))
* **swift:** the same error as the other runtimes for input data that is too deep ([8db656d](https://github.com/hansbinderup/jet/commit/8db656dc59690ac971cc4ce14b84a54fdeb74e2d))
* throw the same first problem in every language ([d698b32](https://github.com/hansbinderup/jet/commit/d698b323afc2b561429bc8dab07a1310c51813c1))
* word every error the same in C++ and Swift as in the other languages ([2933022](https://github.com/hansbinderup/jet/commit/2933022571835c37037fe3e55cef17b872a76426))


### Performance

* **cpp:** allocate about 40% less often when loading a program ([80540d7](https://github.com/hansbinderup/jet/commit/80540d7ffd18a76222dafa997bbb2663659dc4ec))
* **cpp:** evaluate without the lists and strings in between ([ad149c2](https://github.com/hansbinderup/jet/commit/ad149c27070a37a9bc92d69fd06aba09c5679575))
* **cpp:** make distinct() fast on long lists ([b94c32f](https://github.com/hansbinderup/jet/commit/b94c32fd21e7e2b31b9fca6e7b0f0b9fa0ef8712))
* **rust:** evaluate without the lists and strings in between ([9980e5e](https://github.com/hansbinderup/jet/commit/9980e5eeffa69699baf9311f26069cd3a66710b3))
* **rust:** load a program up to 3 times faster ([175960e](https://github.com/hansbinderup/jet/commit/175960ee04e6eae59eba3391e032cf973c96d3c2))


### Documentation

* **bench:** add Dart to the README benchmarks ([4cd9f2c](https://github.com/hansbinderup/jet/commit/4cd9f2cbf322292a7d67ee62b26140142cf9ba74))
* **bench:** add Kotlin and Swift to the README benchmarks ([ad2ab82](https://github.com/hansbinderup/jet/commit/ad2ab822d43b07f981d97189ebf6472409c32940))
* **bench:** refresh the README benchmarks ([5c7a89e](https://github.com/hansbinderup/jet/commit/5c7a89eaa522c74e873b816c21fc41969c5003d4))
* **dart:** add a Flutter demo whose rule you can edit while it runs ([de74f41](https://github.com/hansbinderup/jet/commit/de74f41ef1ebda38b6ba8ad13c9575586ccd8b1c))
* **dart:** add the Dart and Flutter guide and examples ([9651fce](https://github.com/hansbinderup/jet/commit/9651fce06deb9dbad1a709e8c9714f7cc3defd28))
* **dart:** cut the Flutter demo down to one screen ([c11e7a5](https://github.com/hansbinderup/jet/commit/c11e7a5e31af96370e11e3b513472d8eff1e16bf))
* jet-cli and its install on the front page of the site ([f7207ef](https://github.com/hansbinderup/jet/commit/f7207efbf17cb6e4012c042750da25a036029b34))
* **kotlin:** a guide and the examples in Use in your app ([5f85655](https://github.com/hansbinderup/jet/commit/5f856552010a53b153eabc7093dba256decd599f))
* **micro:** bytecode loads 4 to 10 times faster than JSON ([c061380](https://github.com/hansbinderup/jet/commit/c061380abaa6ffd1a8e000a7c5c6bc36657c850c))
* say in the README that no runtime has dependencies ([6ed4614](https://github.com/hansbinderup/jet/commit/6ed4614f148ec970ae35efb0e7296c9cb09dcfaf))
* say that a loaded program can evaluate on many threads at once ([3e462d2](https://github.com/hansbinderup/jet/commit/3e462d2d415bcfe7b5ad8c2b35f704d233fa6109))
* say what time(), int() and int inputs accept at the edges ([848136e](https://github.com/hansbinderup/jet/commit/848136e519e13e4cacf0670cdda693cbdac0b594))
* shorten the README and tidy its badges ([6ab4e03](https://github.com/hansbinderup/jet/commit/6ab4e033efb2aaf399f5248a1009ba3bf205783b))
* show downloads, coverage and fuzzing in the README ([6a4d961](https://github.com/hansbinderup/jet/commit/6a4d961c8f3e3c4bd2d914794510a38959554939))
* **skill:** suggest mapping the app's JSON library to Jet's values ([20c854d](https://github.com/hansbinderup/jet/commit/20c854df99603621d087d569e813b0f95ad81eb6))
* **swift:** a guide and the examples in Use in your app ([df091ce](https://github.com/hansbinderup/jet/commit/df091ce202bc40b370fed591b2bb120b6d48f614))

## [0.7.0](https://github.com/hansbinderup/jet/compare/v0.6.0...v0.7.0) (2026-12-21)


### Features

* **cli:** jet-cli compiles, validates and builds rules for a device described in jet.target.json ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))
* compile rules to micro-jet bytecode in every runtime ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))
* **demo:** a slicker micro-jet view and bytecode converter ([ad54867](https://github.com/hansbinderup/jet/commit/ad54867c250c51c988ee3a85a3b47bedbda1076a))
* **demo:** compile rules to bytecode in the site ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))
* **micro:** load rules as bytecode compiled ahead of time ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))


### Bug fixes

* **cli:** say "1 rule", not "1 rules" ([44d9031](https://github.com/hansbinderup/jet/commit/44d9031fd515b227ca192f9d7d1123b532d98837))
* **micro:** count inputs' defaults in the evaluation stack ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))
* **micro:** load bytecode with a field of an empty record ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))


### Documentation

* a Bytecode guide for micro-jet ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))
* a jet-cli page, and a diagram of the two ways a rule reaches a device ([4a84299](https://github.com/hansbinderup/jet/commit/4a84299c99011ad661b4a18bacbf11fac88e0cf4))
* give micro-jet its own README section and benchmark overview ([4e0c014](https://github.com/hansbinderup/jet/commit/4e0c0147eea52d4e88d386cd3262ea0124c1593c))
* show the Bytecode guide's per-language examples as tabs ([214fc67](https://github.com/hansbinderup/jet/commit/214fc67d31e4164ee296f44436eb6b9f05a69629))
* **spec:** describe the bytecode format ([01810ea](https://github.com/hansbinderup/jet/commit/01810eacbf25920cf41ce6743429767a1629ec45))

## [0.6.0](https://github.com/hansbinderup/jet/compare/v0.5.1...v0.6.0) (2026-12-21)


### Features

* **bench:** benchmark micro-jet next to the other runtimes ([355225c](https://github.com/hansbinderup/jet/commit/355225c70c87d52d8092198e3971737dc9afeac5))
* **editor:** code completion for Jet rules that any editor can use ([42d2c12](https://github.com/hansbinderup/jet/commit/42d2c1241cb1bee49195361254bcf3a6674f5d29))
* **micro:** a Zephyr module, configured with Kconfig ([72774a5](https://github.com/hansbinderup/jet/commit/72774a5add2fd5af61e9f9fa3375a9fa8b3c8387))
* **micro:** C++ wrapper and CMake package ([d459730](https://github.com/hansbinderup/jet/commit/d4597302559b26ccabc84892b1f9843f71048615))
* **micro:** compile-time features and presets ([aa4cbb4](https://github.com/hansbinderup/jet/commit/aa4cbb49717e384299a70b8a49994d49d8a8bc4e))
* **micro:** load and run in one buffer, for as long as you like ([f9c0756](https://github.com/hansbinderup/jet/commit/f9c07567a54f7344d4d1042bf8782b9cb2e04a3d))
* **micro:** micro-jet, a C runtime for microcontrollers ([969dcd0](https://github.com/hansbinderup/jet/commit/969dcd0bff632a99ed4bf662b4abf02ceefff0b6))
* **micro:** take memory from an allocator, for apps with many rules ([1d728f7](https://github.com/hansbinderup/jet/commit/1d728f7346a02a63bea7020ca094d1f9d086786f))
* **sandbox:** completion popup in the rules editor and the builder ([96afc53](https://github.com/hansbinderup/jet/commit/96afc53ff38e0716bd2d69176ac178dc7da8e07e))
* **sandbox:** one Sandbox page with Form and JSON modes on the same rule ([5530e7c](https://github.com/hansbinderup/jet/commit/5530e7cc76c214409fb748442265f9a7e2f101f7))


### Bug fixes

* **sandbox:** steady caret and completion on phones ([0243a3f](https://github.com/hansbinderup/jet/commit/0243a3f8e5206f0d66d22091cb51b87b41dfb211))


### Performance

* **micro:** load and evaluate in less memory, on a smaller stack ([3d9381d](https://github.com/hansbinderup/jet/commit/3d9381de147ded9fbc64c4cc89835c6eaaf044c6))
* **rust:** find input record fields by scanning, not hashing ([d6966d2](https://github.com/hansbinderup/jet/commit/d6966d22086ec3707c52802279fa51d2d76f5380))
* **rust:** pass lambda elements by reference ([7090a08](https://github.com/hansbinderup/jet/commit/7090a0887aa00312eaa6cee587b972e716abb800))
* **rust:** store records as one Arc slice ([77a93b0](https://github.com/hansbinderup/jet/commit/77a93b0767068607256a4736a772ec3d598f7e50))


### Documentation

* add "How Jet runs" and "Use cases" guides ([eebab55](https://github.com/hansbinderup/jet/commit/eebab5520d2952a29c68407ea0d80932405b5adb))
* **bench:** refresh README benchmark numbers after Rust speedups ([f6e8bb4](https://github.com/hansbinderup/jet/commit/f6e8bb425b99b29d9654241eb00e2f6b19fbe6d8))
* **demo:** inline SVG diagrams, code tabs and card grids on the docs site ([18a7679](https://github.com/hansbinderup/jet/commit/18a7679847ac004b009df5813048cc625680e45d))
* explain that the rule stays and the inputs change ([bf063c8](https://github.com/hansbinderup/jet/commit/bf063c8dd646453c421c0ee129ee6dffbf3095a4))
* keep examples short and explain errors in one place ([4f3ff34](https://github.com/hansbinderup/jet/commit/4f3ff347bfb73e4ec954d0ae6760e03c460a0c35))
* **micro:** a micro-jet view on the site, and memory pools in the guide ([98d2787](https://github.com/hansbinderup/jet/commit/98d278779a826d7ffdb82dc861d81926f04f7a82))
* **micro:** add the micro-jet guide ([3a678e0](https://github.com/hansbinderup/jet/commit/3a678e0272d07b9e9f446cf091782fb7fa88224e))
* **micro:** the site's micro-jet programs are Zephyr apps ([ffd361f](https://github.com/hansbinderup/jet/commit/ffd361f3a0f54fdb5d437810d869207a368d8a9d))
* pseudo code for the rule cache, and catch errors in every example ([69e916b](https://github.com/hansbinderup/jet/commit/69e916b53b3c2c85e029e8b3bae2c127d5f85801))
* say loading is fast, just more work than evaluating ([63a299a](https://github.com/hansbinderup/jet/commit/63a299a2fb5d7f71e50b438c359f2de787d8b14d))
* say that Jet runs everywhere, micro-jet included ([e39f028](https://github.com/hansbinderup/jet/commit/e39f02838e1342a31f5e70cfe5270a139b6cb80d))
* **spec:** add a checked example to every operator and method ([e968f1b](https://github.com/hansbinderup/jet/commit/e968f1b4e60cd6ecb71d6abe482aefb576683dfe))

## [0.5.1](https://github.com/hansbinderup/jet/compare/v0.5.0...v0.5.1) (2026-12-18)


### Bug fixes

* cap nesting so deep rules and data can't overflow the stack ([dfa10bf](https://github.com/hansbinderup/jet/commit/dfa10bf3dee178cac0cf2e3d93bcab041f80a4b7))
* **cpp:** report out-of-range numbers as load problems ([1533279](https://github.com/hansbinderup/jet/commit/1533279062315766fb57f058441d56aa97832518))
* **csharp:** reject JSON text with half a surrogate pair ([c086e78](https://github.com/hansbinderup/jet/commit/c086e78a98052cdd10346ff74d01bd08e1d9159e))


### Performance

* **cpp:** build input error paths only when converting fails ([ca3b77e](https://github.com/hansbinderup/jet/commit/ca3b77e8bd675937afb79ee46cce9f4c1c450b51))
* **cpp:** read lambda parameters and record fields without copying ([5fce55e](https://github.com/hansbinderup/jet/commit/5fce55e41a42fe4e90a93f18f649eb98af332ba3))
* **cpp:** work out input conversions once at load time ([32e591a](https://github.com/hansbinderup/jet/commit/32e591af6646f99ac48c9c4c35a695e451bad52d))
* **csharp:** convert inputs straight from JsonNode with converters made at load ([76e59e6](https://github.com/hansbinderup/jet/commit/76e59e61d6b3104ec4edc6fc6d237a7f67dcca9a))
* **csharp:** sort with typed keys instead of LINQ OrderBy ([e171b4a](https://github.com/hansbinderup/jet/commit/e171b4ab686f3072f2ebfd8890f2cb78604c5384))
* **js:** check inputs with converters made at load time ([d7f2779](https://github.com/hansbinderup/jet/commit/d7f2779225e375a7388030533f2dc4361a6222e7))
* **python:** check inputs with converters made at load time ([0b68705](https://github.com/hansbinderup/jet/commit/0b687058598dd9d3ead9d2fe9927ed2d395bb42f))
* **python:** compile checked rules into closures at load time ([dcf83e3](https://github.com/hansbinderup/jet/commit/dcf83e3be7f547df12de5cc36d7d627be8e1e428))
* **rust:** build input error paths only when checking fails ([a13b865](https://github.com/hansbinderup/jet/commit/a13b86501990b6196b83e7db6e67a158a62930af))
* **rust:** convert inputs straight from JSON with converters made at load ([91e3386](https://github.com/hansbinderup/jet/commit/91e3386dff9d73440c191096f51b4ed4c0d82c87))
* **rust:** read record fields without cloning the record ([f0c611c](https://github.com/hansbinderup/jet/commit/f0c611c4ad0975d8a7d00d8d6dfb83659cd4658b))


### Documentation

* add a benchmark overview to the README ([064276b](https://github.com/hansbinderup/jet/commit/064276b9bc94254b1ac3c708857b45f4b31e945d))
* refresh the benchmark numbers after the optimizations ([b174133](https://github.com/hansbinderup/jet/commit/b1741332cd473e2c18081845862cca6ebfc196f4))

## [0.5.0](https://github.com/hansbinderup/jet/compare/v0.4.0...v0.5.0) (2026-12-18)


### Features

* **rust:** add the Rust runtime ([5521a13](https://github.com/hansbinderup/jet/commit/5521a13732438974ecae1cd7abffb19fdb78932b))
* **rust:** package jet-lang-runtime for crates.io ([98e5385](https://github.com/hansbinderup/jet/commit/98e5385eece22e565ac0d48bc390a6f15cf39086))


### Documentation

* **demo:** show Rust in the "Use in your app" view ([847a327](https://github.com/hansbinderup/jet/commit/847a327c2e9201f4b3eff754a2db08b9b7e18c9a))
* make the README user-facing ([d5bc7ae](https://github.com/hansbinderup/jet/commit/d5bc7aeb20c6dcf6b1f8e6bec75522c36861f2a7))
* **rust:** add the Rust guide ([096e047](https://github.com/hansbinderup/jet/commit/096e0476911d26484ff51bf952b5b86280204d35))
* **site:** turn the sandbox into a docs site ([d955dbe](https://github.com/hansbinderup/jet/commit/d955dbec2bb58196736dfe81fba0f2fd74dfc53a))

## [0.4.0](https://github.com/hansbinderup/jet/compare/v0.3.0...v0.4.0) (2026-12-18)


### Features

* **cpp:** add a vcpkg port, jet-lang ([6f166d3](https://github.com/hansbinderup/jet/commit/6f166d38517e2c9917f8df7a4466fb1144e436a7))
* **csharp:** add the C# runtime ([6975b5b](https://github.com/hansbinderup/jet/commit/6975b5bd374b0de634a489c7b87e138074ff9dbc))
* **csharp:** package JetLang.Runtime for NuGet ([3e4def4](https://github.com/hansbinderup/jet/commit/3e4def4b78608818d61f90ba1f5914603efe3e62))


### Documentation

* **csharp:** add the .NET guide ([7c4507c](https://github.com/hansbinderup/jet/commit/7c4507c41df88642ad7c6326234c47834446b30f))
* **demo:** add a "Use in your app" view with examples per runtime ([a6d066d](https://github.com/hansbinderup/jet/commit/a6d066d10fbea15efc5b9e8c885d001568dcb63b))
* **demo:** show C# in the "Use in your app" view ([d675aca](https://github.com/hansbinderup/jet/commit/d675aca6d2fafcd4b10c7b348fdf1d2e62775af3))

## [0.3.0](https://github.com/hansbinderup/jet/compare/v0.2.2...v0.3.0) (2026-12-18)


### Features

* **python:** add the Python runtime ([bbc5449](https://github.com/hansbinderup/jet/commit/bbc5449d267246d3e7298ec8640a331624c1f9bf))
* **python:** package jet-lang-runtime for PyPI ([371660b](https://github.com/hansbinderup/jet/commit/371660b63aee4daf7d1da3e3f97b90a482466392))


### Documentation

* **python:** add the Python guide ([cd8654a](https://github.com/hansbinderup/jet/commit/cd8654a957368dacbf50ca88d35bcc58e12b4fcb))

## [0.2.2](https://github.com/hansbinderup/jet/compare/v0.2.1...v0.2.2) (2026-12-18)


### Bug fixes

* **js:** publish the npm package as @jet-lang/runtime ([a8f931e](https://github.com/hansbinderup/jet/commit/a8f931e930022c51e8f5250a124d6620b52b92d0))

## [0.2.1](https://github.com/hansbinderup/jet/compare/v0.2.0...v0.2.1) (2026-12-18)


### Bug fixes

* **js:** publish the npm package as jet-runtime ([a65ff1f](https://github.com/hansbinderup/jet/commit/a65ff1f5cb70768c4c95df83937741c344436d55))

## [0.2.0](https://github.com/hansbinderup/jet/compare/v0.1.0...v0.2.0) (2026-12-18)


### Features

* package the runtimes for npm and CMake ([8b245be](https://github.com/hansbinderup/jet/commit/8b245be3dad255d8249006cc86a4334780173aa6))


### Documentation

* add an AI skill for writing Jet rules ([bdebf12](https://github.com/hansbinderup/jet/commit/bdebf122395dc298943e2102fdd6afffae0de492))
* explain installing the packages, commit messages and releases ([54d4972](https://github.com/hansbinderup/jet/commit/54d49726e0bfa330f4c8130018a15afe627c10bc))
* **spec:** point to the sandbox reference, examples and builder ([b9112c8](https://github.com/hansbinderup/jet/commit/b9112c8706bc3d99f9df0da3b93778b6cdb947f0))
