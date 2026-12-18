# Changelog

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
