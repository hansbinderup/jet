{
  description = "Jet: readable logic in JSON. jet-cli runs and tests rules, and compiles them to micro-jet bytecode.";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" "x86_64-darwin" "aarch64-darwin" ];
      forAll = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      packages = forAll (pkgs: rec {
        jet-cli = pkgs.rustPlatform.buildRustPackage {
          pname = "jet-cli";
          version = nixpkgs.lib.removeSuffix "\n" (builtins.readFile ./version.txt);
          src = ./.;
          cargoRoot = "tools/jet-cli";
          buildAndTestSubdir = "tools/jet-cli";
          cargoLock.lockFile = ./tools/jet-cli/Cargo.lock;
          # build.rs generates the Rust runtime from the spec and langs/rust.
          nativeBuildInputs = [ pkgs.python3 ];
          meta = {
            description = "The Jet command line tool: run, test and check Jet rules, and compile them to micro-jet bytecode";
            homepage = "https://github.com/hansbinderup/jet";
            license = nixpkgs.lib.licenses.mit;
            mainProgram = "jet-cli";
          };
        };
        default = jet-cli;
      });

      apps = forAll (pkgs: rec {
        jet-cli = { type = "app"; program = "${self.packages.${pkgs.system}.jet-cli}/bin/jet-cli"; };
        default = jet-cli;
      });
    };
}
