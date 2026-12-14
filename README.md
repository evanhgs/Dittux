<div align="center">

<img src="unix/resources/dittux.png" width="96" alt="">

# Dittux

**L'historique du presse-papiers de Ditto, sur Windows, macOS et Linux.**

Tout ce que tu copies reste à portée de main : un raccourci, tu tapes trois lettres, Entrée.

[![Build & Release](https://github.com/evanhgs/Dittux/actions/workflows/build.yml/badge.svg?branch=master)](https://github.com/evanhgs/Dittux/actions/workflows/build.yml)
[![Dernière version](https://img.shields.io/github/v/release/evanhgs/Dittux?label=version)](https://github.com/evanhgs/Dittux/releases/latest)
[![Licence GPL-3.0](https://img.shields.io/badge/licence-GPL--3.0-blue)](LICENSE)

</div>

---

## Télécharger

| Système | Télécharger | |
|---|---|---|
| **Windows** 10 / 11 | [**Dittux-Windows-Setup.exe**](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-Windows-Setup.exe) | assistant d'installation |
| **macOS** 13 et + (Intel, Apple Silicon) | [**Dittux-macOS.dmg**](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-macOS.dmg) | glisser dans Applications |
| **Ubuntu / Debian** (Ubuntu 24.04 et +, Debian 13) | [**Dittux-Linux-amd64.deb**](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-Linux-amd64.deb) | double-clic → Installer |
| **Autres Linux** (Fedora, Arch, openSUSE…) | [**Dittux-Linux-x86_64.AppImage**](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-Linux-x86_64.AppImage) | s'installe tout seul |

Chaque fichier est complet : **rien d'autre à installer** (ni Qt, ni runtime, ni terminal). Les liens pointent
toujours vers la dernière version ; les précédentes sont dans les [Releases](https://github.com/evanhgs/Dittux/releases).

---

## L'idée

[Ditto](https://github.com/sabrogden/Ditto) est, depuis 2003, l'un des meilleurs gestionnaires de presse-papiers
sous Windows : il garde tout ce que tu copies (texte, images, liens, fichiers) et te le rend en une seconde. Mais il
n'existe que sous Windows. Quand on passe d'un PC à un Mac ou à un Linux, on perd ce réflexe.

**Dittux** est un fork de Ditto qui l'emmène partout :

- **la même expérience** sur les trois systèmes : un raccourci global, une petite fenêtre de recherche, Entrée pour coller ;
- **le même format de base de données** (`Ditto.db`) : un historique Windows s'ouvre tel quel sur Mac ou Linux ;
- **local d'abord** : pas de compte, pas de cloud, pas de télémétrie. Tes données restent sur ta machine ;
- **libre et gratuit**, sous licence GPL-3.0, entièrement construit et distribué par GitHub (aucun serveur à payer) ;
- **un clic pour installer** : l'installateur fait tout le reste (démarrage avec la session, raccourci clavier, icône).

Sous Windows, Dittux installe l'application Ditto native et complète de ce dépôt. Sous macOS et Linux, c'est une
réécriture en Qt 6 / C++20 qui reprend le cœur de Ditto et grandit version après version (voir la
[feuille de route](#feuille-de-route)).

---

## Installer

### Windows

1. Télécharger [`Dittux-Windows-Setup.exe`](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-Windows-Setup.exe) et l'ouvrir.
2. Si Windows affiche **« Windows a protégé votre ordinateur »** : cliquer *Informations complémentaires*, puis
   *Exécuter quand même* (explication [plus bas](#pourquoi-ces-avertissements-de-sécurité)).
3. *Installer*, puis *Terminer* : Dittux démarre.

L'installation se fait pour ton compte uniquement (pas de mot de passe administrateur), avec démarrage automatique.
Si Ditto était déjà installé, Dittux reprend son historique et ses réglages, et le remplace au démarrage de Windows.

### macOS

1. Télécharger [`Dittux-macOS.dmg`](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-macOS.dmg) et l'ouvrir.
2. Glisser **Dittux** sur le dossier **Applications**.
3. Ouvrir Dittux depuis Applications. La première fois, macOS refuse : ouvrir **Réglages Système → Confidentialité et
   sécurité**, descendre jusqu'à « Dittux a été bloqué » et cliquer **Ouvrir quand même**.
4. Pour que Dittux colle directement dans l'application active, autoriser Dittux dans **Confidentialité et sécurité →
   Accessibilité** (macOS le propose au premier collage). Sans cette autorisation, le clip est mis dans le
   presse-papiers et il suffit de faire Cmd+V.

Dittux vit dans la barre des menus (pas d'icône dans le Dock) et se lance à chaque ouverture de session.

### Ubuntu / Debian

1. Télécharger [`Dittux-Linux-amd64.deb`](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-Linux-amd64.deb).
2. Double-cliquer dessus → **Installer** (ou `sudo apt install ./Dittux-Linux-amd64.deb`).
3. Lancer **Dittux** depuis la liste des applications. Il se lancera ensuite tout seul à chaque ouverture de session.

### Autres distributions Linux (AppImage)

1. Télécharger [`Dittux-Linux-x86_64.AppImage`](https://github.com/evanhgs/Dittux/releases/latest/download/Dittux-Linux-x86_64.AppImage).
2. Clic droit → **Propriétés** → cocher **Autoriser l'exécution comme un programme** (ou `chmod +x Dittux-Linux-x86_64.AppImage`).
3. Double-cliquer dessus. Dittux s'installe dans `~/.local/bin`, s'ajoute au menu des applications et au démarrage
   de la session. Le fichier téléchargé peut ensuite être supprimé.

Pour mettre à jour, il suffit de lancer la nouvelle AppImage : elle remplace l'ancienne.

### Pourquoi ces avertissements de sécurité ?

Windows et macOS demandent aux éditeurs de payer un certificat (environ 100 € par an chez Apple, souvent plus chez
Microsoft) pour que leurs applications soient reconnues sans avertissement. Dittux est un projet libre et gratuit
qui ne paie aucun service : ses installateurs ne sont donc pas « notarisés ». Ils sont construits automatiquement et
publiquement par GitHub Actions à partir du code de ce dépôt ; l'empreinte de chaque fichier est publiée avec
chaque version (`SHA256SUMS.txt`). L'avertissement n'apparaît qu'au premier lancement.

---

## Utiliser

| | Windows | macOS | Linux |
|---|---|---|---|
| Ouvrir l'historique | **Ctrl+`** (Ctrl+ù en AZERTY) | **Cmd+`** | **Ctrl+ù** |
| Coller le clip choisi | Entrée ou double-clic | Entrée ou double-clic | Entrée, puis **Ctrl+V** ¹ |

- **Rechercher** : taper directement, la liste se filtre.
- **Naviguer** : ↑ ↓, Page préc./suiv., Début, Fin. **Fermer** : Échap ou clic en dehors.
- **Coller la ligne N** : Ctrl+1 … Ctrl+9 (Cmd sur Mac).
- **Supprimer un clip** : Maj+Suppr, ou clic droit → Supprimer.
- **Vider tout l'historique** : Ctrl+Maj+Suppr, clic droit → Tout supprimer…, ou icône → Supprimer tous les clips…
  (une confirmation est demandée, puis le fichier est compacté pour que rien ne reste sur le disque).
  Sous Windows : Ctrl+A dans la liste, puis Suppr.
- **Icône** (barre des menus / zone de notification) : afficher, mettre la capture en pause, changer le raccourci,
  lancement à l'ouverture de session, tout supprimer, quitter.
- Les mots de passe copiés depuis un gestionnaire de mots de passe ne sont pas enregistrés.

¹ Sous Linux Wayland, une application n'a pas le droit de simuler une frappe clavier : Dittux place le clip dans le
presse-papiers, il reste à faire Ctrl+V. Sous Windows, toutes les fonctions de Ditto sont disponibles
(groupes, clips collants, éditeur, synchronisation réseau…) : voir le [wiki de Ditto](https://github.com/sabrogden/Ditto/wiki).

**Où sont mes données ?** Dans un seul fichier `Ditto.db` :
`%APPDATA%\Ditto` (Windows), `~/Library/Application Support/Dittux` (macOS), `~/.local/share/Dittux` (Linux).
Il peut être copié d'une machine à l'autre.

### Désinstaller

- **Windows** : Paramètres → Applications → Dittux → Désinstaller.
- **macOS** : quitter Dittux, mettre `Applications/Dittux.app` à la corbeille, supprimer
  `~/Library/LaunchAgents/fr.dittux.app.plist`.
- **Linux** : `dittux --uninstall` (ou `~/.local/bin/Dittux.AppImage --uninstall`) retire le démarrage automatique,
  le raccourci et l'AppImage ; pour le paquet : `sudo apt remove dittux`.

L'historique n'est jamais supprimé par la désinstallation.

---

## Feuille de route

Sous Windows, Dittux est déjà complet (c'est Ditto). Le travail porte sur macOS et Linux :

- [x] Surveillance du presse-papiers, historique SQLite compatible Ditto, recherche
- [x] Raccourci global, fenêtre de collage rapide, collage automatique (macOS)
- [x] Installateurs en un clic, démarrage avec la session, mises à jour par simple réinstallation
- [ ] Fenêtre de préférences (taille de l'historique, raccourci, applications exclues)
- [ ] Groupes, clips collants, raccourcis par clip, éditeur de clip
- [ ] Collage automatique sous Wayland (portail *RemoteDesktop*)
- [ ] Import / export, base chiffrée, synchronisation entre machines (« Friends » de Ditto)
- [ ] Rebaptiser complètement l'application Windows (nom de l'exécutable, écrans) en Dittux

Les idées et retours sont les bienvenus dans les [issues](https://github.com/evanhgs/Dittux/issues).

---

## Organisation du dépôt

```
.
├── README.md                ← ce fichier
├── VERSION                  ← version majeure.mineure (le numéro de build CI complète)
├── .github/workflows/       ← build.yml : compile les 4 paquets, publie les Releases
├── src/ … CP_Main_10.sln    ← application Windows (Ditto, C++ / MFC)
├── DittoSetup/Dittux.iss    ← installateur Windows (Inno Setup)
├── unix/                    ← application macOS / Linux (Qt 6, C++20)
│   ├── src/                 ← core (base, formats), ui, platform/{mac,linux}
│   ├── tests/
│   ├── packaging/           ← .dmg (macOS), AppImage et lanceur (Linux)
│   ├── install-macos.command, install-linux.sh   ← installation depuis les sources
│   └── README.md            ← détails techniques du portage
└── docs/
    ├── developpement.md     ← compiler, tester, publier une version
    └── ditto-windows.md     ← README d'origine de Ditto
```

Pour compiler soi-même ou contribuer : **[docs/developpement.md](docs/developpement.md)**.

---

## Crédits et licence

Dittux est un fork de [**Ditto**](https://github.com/sabrogden/Ditto), créé et maintenu par Scott Brogden et ses
contributeurs depuis 2003. Tout le mérite de l'application Windows leur revient ; Dittux y ajoute le portage
macOS / Linux et la distribution multiplateforme.

Distribué sous licence [GNU GPL v3](LICENSE), comme Ditto.
