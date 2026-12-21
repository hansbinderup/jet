{
  description = "Jet: readable logic in JSON. jet-cli compiles rules to micro-jet bytecode.";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" "x86_64-darwin" "aarch64-darwin" ];
      forAll = f: nixpkgs.lib.genAttrs systems (system: f nixpkgs.legacyPackages.${system});
    in
    {
      packages = forAll (pkgs: rec {
        jet-cli = pkgs.stdenv.mkDerivation {
          pname = "jet-cli";
          version = nixpkgs.lib.removeSuffix "\n" (builtins.readFile ./version.txt);
          src = ./.;
          nativeBuildInputs = [ pkgs.cmake pkgs.python3 ];
          # microjet.h is generated from the spec and langs/c-micro, then built into the tool.
          preConfigure = ''
            python3 generator/generate.py c-micro
            cmakeDir=$PWD/tools/jet-cli
          '';
          meta = {
            description = "The Jet command line tool: compile Jet rules to micro-jet bytecode";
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
