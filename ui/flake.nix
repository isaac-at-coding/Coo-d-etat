{
  description = "Coo d’État: pure-QML Basecamp view over the coo_d_etat_core module";

  inputs = {
    logos-module-builder.url = "github:logos-co/logos-module-builder/0.3.1";
    # The core in this repository, always the same revision as the view.
    coo_d_etat_core.url = "path:../core";
    coo_d_etat_core.inputs.logos-module-builder.follows = "logos-module-builder";
  };

  outputs = inputs@{ logos-module-builder, ... }:
    logos-module-builder.lib.mkLogosQmlModule {
      src = ./.;
      configFile = ./metadata.json;
      flakeInputs = inputs;
    };
}
