# Third-party notices

nexiloopOS combines several upstream projects. Each subtree keeps its own
licence and copyright notices.

## Cutefish stack

`os/cutefish/` contains pinned upstream Cutefish repositories. They are
primarily BSD-style licensed; see each project directory for its licence.
The compositor protocol implementation additionally uses the upstream
`ext-background-effect-v1` Wayland protocol XML, retaining its copyright and
licence notice.

## Rust application stack

`apps/` uses zgx, zgx-terminal and related Rust dependencies pinned in
`apps/Cargo.toml`. The terminal derives from the MIT-licensed zgx terminal
example; its MIT notice is kept in the application subtree. Additional Rust
crate licences are recorded in the Cargo lockfile and installed package
metadata.

## Cupertino

`third-party/cupertino/` is vendored upstream Cupertino code under its own
GPL/MPL notices. nexiloopOS uses it as the basis for its settings application;
no licensing terms are removed or relicensed by the integration.

## Compatibility layers

The Mac and Windows application bridges use Darling, Wine, DXVK, VKD3D-Proton
and umu/Proton when those packages are installed. They are external projects
under their respective licences and are not vendored in this repository.

## Artwork and fonts

nexiloopOS uses the Cutefish wallpaper/icon/theme assets imported with their
upstream licences. Apple and pearOS artwork, fonts and code are not included.
Inter is the intended default interface font when installed; users may install
licensed fonts separately.
