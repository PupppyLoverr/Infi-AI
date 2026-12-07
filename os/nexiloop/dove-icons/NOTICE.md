# Dove's icon library in nexiloopOS

Source: https://github.com/PupppyLoverr/Dove at aa48d96a9e46fce7cff15e61dc4afc9f67be196e.

* `k22/`: the K22 icon pack v5, `apps/dove/assets/icons` in Dove. These are original K22 drawings
  (Dove's THIRD_PARTY_NOTICES.md), distributed under Dove's Apache License 2.0
  (`LICENSE-dove-apache-2.0.txt`). Third-party brand marks (`brand-*`, `*-mark`, `cursor-agent`,
  `sparkle-agent`, Hermes) are left out.
* `symbols/`: the file-type glyphs Dove uses (`apps/dove/assets/file-icons/files`), from Symbols by
  Miguel Solorio, https://github.com/miguelsolorio/vscode-symbols, MIT (`symbols/LICENSE.symbols`).

`apply.py` writes them into the notch, the toolkit, the shell, Settings' sidebar and the Cutefish
freedesktop theme. Names it does not map keep their old icon (Solar in the notch; the Colloid-based
Cutefish theme, then hicolor and breeze, everywhere else).
