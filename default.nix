{
  lib,
  stdenv,
  qt6Packages,
  cmake,
  makeWrapper,
  botan3,
  libgit2,
  libsecret,
  pkg-config,
  xvfb-run,
  installShellFiles,
  aspell,
  kdePackages ? null,
  useKdeIntegration ? false,
  useQlitehtml ? false,
}:

let
  pname = "qownnotes";
  appname = "QOwnNotes";
  versionMatch = builtins.match ".*#define VERSION \"([0-9.]+)\".*" (
    builtins.readFile ./src/version.h
  );
  version = if versionMatch != null then builtins.head versionMatch else "unknown";
in
assert lib.assertMsg (
  !useKdeIntegration || stdenv.hostPlatform.isLinux
) "KDE integration is currently supported only on Linux";
assert lib.assertMsg (
  !useKdeIntegration || kdePackages != null
) "KDE integration requires kdePackages";
stdenv.mkDerivation (finalAttrs: {
  inherit pname appname version;

  src = builtins.path {
    path = ./src;
    name = "qownnotes";
  };

  nativeBuildInputs = [
    cmake
    qt6Packages.qttools
    qt6Packages.wrapQtAppsHook
    pkg-config
    installShellFiles
  ]
  ++ lib.optionals useKdeIntegration [ kdePackages.extra-cmake-modules ]
  ++ lib.optionals stdenv.hostPlatform.isLinux [ xvfb-run ]
  ++ lib.optionals stdenv.hostPlatform.isDarwin [ makeWrapper ];

  buildInputs = [
    qt6Packages.qtbase
    qt6Packages.qtdeclarative
    qt6Packages.qtimageformats
    qt6Packages.qtsvg
    qt6Packages.qtwebsockets
    botan3
    libgit2
    aspell
  ]
  ++ lib.optionals useKdeIntegration [
    kdePackages.kcolorscheme
    kdePackages.kcoreaddons
    kdePackages.kcrash
    kdePackages.kglobalaccel
    kdePackages.knotifications
    kdePackages.plasma-activities
    kdePackages.kwindowsystem
    kdePackages.purpose
  ]
  ++ lib.optionals stdenv.hostPlatform.isLinux [
    libsecret
    qt6Packages.qtwayland
  ];

  cmakeFlags = [
    "-DQON_QT6_BUILD=ON"
    "-DBUILD_WITH_SYSTEM_BOTAN=ON"
    "-DBUILD_WITH_LIBGIT2=ON"
    "-DBUILD_WITH_ASPELL=ON"
    (lib.cmakeBool "QON_KDE_INTEGRATION" useKdeIntegration)
  ]
  ++ lib.optionals useQlitehtml [
    "-DUSE_QLITEHTML=ON"
    "-DQLITEHTML_LIBRARY_TYPE=STATIC"
  ];

  # Install shell completion on Linux (with xvfb-run)
  postInstall =
    lib.optionalString stdenv.hostPlatform.isLinux ''
      installShellCompletion --cmd ${finalAttrs.appname} \
        --bash <(xvfb-run $out/bin/${finalAttrs.appname} --completion bash) \
        --fish <(xvfb-run $out/bin/${finalAttrs.appname} --completion fish)
      installShellCompletion --cmd ${finalAttrs.pname} \
        --bash <(xvfb-run $out/bin/${finalAttrs.appname} --completion bash) \
        --fish <(xvfb-run $out/bin/${finalAttrs.appname} --completion fish)
    ''
    # Install shell completion on macOS
    + lib.optionalString stdenv.hostPlatform.isDarwin ''
      installShellCompletion --cmd ${finalAttrs.pname} \
        --bash <($out/bin/${finalAttrs.appname} --completion bash) \
        --fish <($out/bin/${finalAttrs.appname} --completion fish)
    ''
    # Create a lowercase symlink for Linux
    + lib.optionalString stdenv.hostPlatform.isLinux ''
      ln -s $out/bin/${finalAttrs.appname} $out/bin/${finalAttrs.pname}
    ''
    # Rename application for macOS as lowercase binary
    + lib.optionalString stdenv.hostPlatform.isDarwin ''
      # Prevent "same file" error
      mv $out/bin/${finalAttrs.appname} $out/bin/${finalAttrs.pname}.bin
      mv $out/bin/${finalAttrs.pname}.bin $out/bin/${finalAttrs.pname}
    '';

  meta = {
    description = "Plain-text file notepad and todo-list manager with markdown support and Nextcloud/ownCloud integration";
    homepage = "https://www.qownnotes.org/";
    changelog = "https://www.qownnotes.org/changelog.html";
    downloadPage = "https://github.com/pbek/QOwnNotes/releases/tag/v${finalAttrs.version}";
    license = lib.licenses.gpl2Only;
    maintainers = with lib.maintainers; [
      pbek
      totoroot
      matthiasbeyer
    ];
    platforms = lib.platforms.unix;
    mainProgram = "qownnotes";
  };
})
