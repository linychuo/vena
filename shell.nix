{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  buildInputs = with pkgs; [
    clang
    lld
    pkg-config
    unzip
    curl
    patchelf
    vulkan-loader
    vulkan-headers
    mesa
    wayland
    libxkbcommon
    libx11
    libxcb
    xorgproto
    freetype
    harfbuzz
    fontconfig
    gtk3
    libayatana-appindicator
    rpm
    dpkg
  ];
}
