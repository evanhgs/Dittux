# Développer Dittux

Deux applications vivent dans ce dépôt :

| | Code | Compilation | Paquet |
|---|---|---|---|
| **Windows** | `src/`, `Shared/`, `CP_Main_10.sln` (C++ / MFC, Ditto) | Visual Studio 2022 + MFC | `DittoSetup/Dittux.iss` (Inno Setup 6) |
| **macOS / Linux** | `unix/` (Qt 6, C++20) | CMake ≥ 3.21, Ninja, Qt ≥ 6.4 | `unix/packaging/` |

Les deux partagent SQLite (`src/sqlite/`, SQLite3 Multiple Ciphers) et le format de la base `Ditto.db`.
Les détails du portage (architecture, limites par système) sont dans [`unix/README.md`](../unix/README.md).

## Compiler et installer depuis les sources

### Linux (Ubuntu / Debian)

```sh
./unix/install-linux.sh            # dépendances apt, compilation, tests, installation dans ~/.local, lancement
./unix/install-linux.sh --uninstall
```

Ou à la main :

```sh
sudo apt install cmake ninja-build g++ qt6-base-dev libgl-dev
cmake -S unix -B unix/build -G Ninja
cmake --build unix/build
QT_QPA_PLATFORM=offscreen ctest --test-dir unix/build --output-on-failure
./unix/build/dittux --show
```

Paquet `.deb` : `cmake -S unix -B unix/build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr`,
puis `cmake --build unix/build-release && (cd unix/build-release && cpack)`.
AppImage : `unix/packaging/linux/build-appimage.sh unix/build-release dist` (télécharge linuxdeploy).

### macOS

```sh
./unix/install-macos.command       # Homebrew (cmake, ninja, qt), compilation, tests, /Applications, lancement
```

Ou à la main avec Homebrew :

```sh
brew install cmake ninja qt
cmake -S unix -B unix/build -G Ninja -DCMAKE_PREFIX_PATH=$(brew --prefix qt)
cmake --build unix/build && ctest --test-dir unix/build --output-on-failure
open unix/build/Dittux.app
```

Image disque : `unix/packaging/macos/build-dmg.sh unix/build-release dist` (`macdeployqt` dans le PATH).

### Windows

Ouvrir `CP_Main_10.sln` dans Visual Studio 2022 (charge de travail « Développement Desktop en C++ » avec MFC),
configuration **Release | x64**. En ligne de commande :

```bat
nuget restore CP_Main_10.sln
msbuild CP_Main_10.sln /m /p:Configuration=Release /p:Platform=x64
"%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" DittoSetup\Dittux.iss
```

L'installateur est produit dans `DittoSetup\output\Dittux-Windows-Setup.exe`.

## Intégration continue et versions

Un seul workflow, [`.github/workflows/build.yml`](../.github/workflows/build.yml), sur les runners gratuits de GitHub :

| Job | Runner | Produit |
|---|---|---|
| `windows` | windows-latest | `Dittux-Windows-Setup.exe` |
| `macos` | macos-latest | `Dittux-macOS.dmg` (universel Intel + Apple Silicon, Qt embarqué) |
| `linux-deb` | ubuntu-24.04 | `Dittux-Linux-amd64.deb` (dépendances calculées par `dpkg-shlibdeps`) |
| `linux-appimage` | ubuntu-22.04 | `Dittux-Linux-x86_64.AppImage` (Qt embarqué, glibc ancienne = large compatibilité) |
| `release` | ubuntu-latest | GitHub Release (push sur `master` uniquement) |

- **Chaque push et chaque pull request** compile et teste les quatre paquets ; ils sont téléchargeables dans
  l'onglet *Actions* (section *Artifacts* du run) pour essayer une branche.
- **Chaque push sur `master`** publie en plus une Release `vX.Y.N` : `X.Y` vient du fichier [`VERSION`](../VERSION),
  `N` est le numéro du run. Pour passer en 1.1 ou 2.0, modifier `VERSION`.
- Les fichiers ont des **noms fixes** : `https://github.com/evanhgs/Dittux/releases/latest/download/<fichier>` pointe
  toujours vers la dernière version (liens du README).

Workflow conseillé : travailler sur une branche, vérifier que la CI est verte (et essayer ses artefacts), puis
fusionner dans `master` pour publier.

### Signature des installateurs

Les installateurs ne sont pas signés (aucun service payant) : Windows SmartScreen et macOS Gatekeeper affichent un
avertissement au premier lancement (procédure dans le README). Pistes gratuites pour plus tard :

- **Windows** : [SignPath Foundation](https://signpath.org) signe gratuitement les projets open source (c'est ce
  qu'utilise Ditto) ; l'action `signpath/github-action-submit-signing-request` s'insère avant l'étape Inno Setup.
- **macOS** : pas d'alternative gratuite à l'Apple Developer Program (99 $/an) pour la notarisation.

## Comment l'app s'intègre au système (macOS / Linux)

Les installateurs restent minimes : c'est l'application qui se configure au premier lancement
(`unix/src/platform/Autostart.cpp`).

- **Démarrage avec la session** : activé au premier lancement depuis un emplacement installé (`/Applications`,
  `/usr`, `~/.local/bin`, AppImage installée) ; jamais pour un build de développement. Réglable depuis l'icône.
  Fichiers : `~/Library/LaunchAgents/fr.dittux.app.plist`, `~/.config/autostart/fr.dittux.app.desktop`.
- **Raccourci global sous Linux** : Wayland interdit l'écoute globale du clavier ; Dittux crée un raccourci
  personnalisé GNOME (`gsettings`) qui exécute `dittux --show`. L'instance déjà lancée reçoit la demande par un
  socket local (instance unique), avec le jeton d'activation Wayland pour prendre le focus.
- **Presse-papiers sous GNOME Wayland** : GNOME n'expose pas le protocole *data-control* ; Dittux tourne via
  XWayland, où chaque copie est signalée (XFixes).
- **AppImage** : lancée depuis un autre endroit, elle se copie dans `~/.local/bin/Dittux.AppImage`, crée son entrée
  de menu, puis relance la copie installée (ce qui sert aussi de mise à jour).
- `dittux --uninstall` défait tout ce que l'app a créé (l'historique est conservé). `dittux --version` affiche la version.
