# Deskflow Plus (fork pinkfloydFR)

Fork de `wesleypayton/deskflow-plus` (lui-même basé sur Deskflow 1.27). Branche par défaut : `master`.
Ce fichier résume le fonctionnement spécifique à ce fork et les modifications faites en décembre 2026.
Répondre à l'utilisateur en français.

## Contexte d'usage

- Serveur : PC « COLOSSUS » (`D:\_System\DeskflowPlus`), client : PC portable « PC-BARO ».
- Les deux tournent en **copie portable** (dossier copiable, réglages dedans) avec le **service Windows `DeskflowPlus`**.
- L'utilisateur veut : démarrage discret dans la zone de notification, contrôle des fenêtres admin, mises à jour automatiques.

## Comportement ajouté dans ce fork

### Démarrage toujours réduit (`src/lib/gui/MainWindow.cpp`, `Messages.cpp`)
- `MainWindow::open()` masque toujours la fenêtre, quel que soit le réglage « Autohide » ou `--background`.
- Tant que la fenêtre est masquée, aucune popup : adresse manquante, échec de démarrage du cœur, service hors ligne
  (`daemonIpcClientConnectionFailed`) et erreurs critiques (`showErrorDialog`) vont dans le journal ou en bulle de
  la zone de notification. Ainsi un serveur introuvable ne fait jamais apparaître la fenêtre.

### Fenêtres admin = mode Service
- Windows (UIPI) interdit à un processus utilisateur normal de piloter une fenêtre admin. Seul le démon
  (service, droits système, `daemon/elevate=true`) lance un cœur capable de le faire.
- En mode Bureau (`processMode=1`), ça ne marche pas. En mode Service (`processMode=0`), si.
- **Le démon et l'appli doivent être du même build** : sinon « daemon ipc version mismatch » et le démon refuse.
  Un démon d'une autre installation (ex. `Program Files\Deskflow Plus`) lance le cœur non modifié.
- `MainWindow::isAdminServiceReady()` : le service existe ET pointe vers le `deskflow-daemon.exe` du dossier courant.
- `MainWindow::installAdminService()` : écrit un `.cmd` temporaire et le lance en administrateur (une invite UAC) :
  `sc stop`, `sc create` ou `sc config` (binPath vers ce dossier), `sc failure`, `sc start`. Puis il passe
  `processMode=Service`, `daemon/elevate=true` et relance le cœur.
- Au démarrage (4 s après), si le service n'est pas prêt : bulle « Click here to enable them » ; le clic lance
  l'installation. Le menu de l'icône contient l'entrée « Enable admin windows support… », remplacée par
  « ✅ Admin windows supported » (désactivée) quand tout est en place (`updateAdminServiceAction()`).
- Si le dossier de l'appli change de place, la bulle réapparaît pour repointer le service.

### Copie portable
- Portable = présence de `settings\Deskflow Plus.conf` à côté de `deskflow.exe` (`Settings::isPortableMode()`).
- Tout vit alors dans `settings\` : réglages, `deskflow-server.conf`, journal du démon, et **`settings\tls\`**
  (`deskflow.pem` = identité de la machine, `trusted-clients` / `trusted-servers` = machines reconnues).
- Changer de dossier de réglages sans copier `tls\` oblige à réassocier les deux machines (empreintes inconnues).

### Mises à jour automatiques (`Updater.cpp`, `UpdateRelease.cpp`, `DaemonUpdater.cpp`)
- Source : les releases de **ce fork** (`kUrlReleases` dans `src/lib/common/UrlConstants.h`).
- Copie installée : asset `deskflow-plus-X.Y.Z-win-x64-setup.exe` (installeur MSI, comme upstream).
- **Copie portable** : asset `deskflow-plus-X.Y.Z-win-x64-portable.zip`. Le service (`DaemonUpdater::runPortableUpdate`)
  télécharge le zip, vérifie son SHA-256 (champ `digest` de GitHub), le dézippe (`tar.exe`), puis lance
  `apply-update.cmd` : `sc stop` → arrêt des processus → `robocopy ... /XD settings` → `sc start`.
  Au redémarrage, le nouveau service relance l'appli pour l'utilisateur connecté (`restartAppAfterUpdate`).
  `settings\` n'est jamais écrasé.
- Sans service, une copie portable se contente d'ouvrir la page de la release.
- Le premier contrôle a lieu 30 s après le lancement, puis toutes les 24 h. Réglage : `gui/updateMode`
  (`ask`, `always`, `never`) et `gui/updateTestBuilds`.
- Piège : un build dont la version est plus basse que la dernière release se met à jour vers elle (c'est arrivé :
  un build 1.0.1.2 a voulu installer la 1.0.1.4 d'upstream). La version vient du tag git, voir ci-dessous.

## Compiler

Chaîne d'outils (Windows) : `E:\____MESDEVS\MyDeskflow` (BuildTools VS, Qt 6.8.3 msvc2022_64, OpenSSL, Python).
Script de build utilisé : `D:\Temp\build2.bat` (vcvars64, CMake + Ninja de BuildTools, configure dans
`D:\Temp\dfp-build`, `-DBUILD_TESTS=OFF -DBUILD_INSTALLER=OFF`). Les binaires sortent dans `dfp-build\bin`.
Il faut y ajouter à la main `legacy.dll`, `libcrypto-3-x64.dll`, `libssl-3-x64.dll` (copiées d'une installation existante)
pour obtenir un dossier complet. Le build modifie les fichiers `translations/*.ts` : ne commiter que `deskflow_fr.ts`.
**Repartir de zéro avant une release** (`ninja -t clean` dans `dfp-build`) : après un changement de `.ui` ou de `.h`, des
fichiers peuvent ne pas être recompilés, et l'appli garde l'ancienne interface.

## Publier une version

1. Commiter, puis tag annoté `plus-vX.Y.Z` sur le commit (la version de l'appli vient du dernier tag
   `plus-v*`, le 4e nombre compte les commits depuis le tag) et `git push origin master plus-vX.Y.Z`.
2. Compiler (la version doit s'afficher `X.Y.Z.0`), compléter `bin` avec les 3 DLL OpenSSL.
3. `deploy\windows\make-portable-zip.ps1 -BinDir <bin> -Version X.Y.Z -OutDir <dossier>` (crée aussi un
   `settings\Deskflow Plus.conf` vide dans le zip, ce qui rend la copie portable).
4. `gh release create plus-vX.Y.Z <zip> --repo pinkfloydFR/deskflow-plus --title "Deskflow Plus X.Y.Z" --notes "..."`.
   Le nom du zip doit être exactement `deskflow-plus-X.Y.Z-win-x64-portable.zip`.
5. Les deux PC proposent la mise à jour d'eux-mêmes. **Demander l'accord de l'utilisateur avant de publier.**

## Historique des versions

- **1.0.2** : démarrage toujours réduit et sans popup, installation du service en un clic, mises à jour par zip portable
  depuis ce fork, ajout de `make-portable-zip.ps1`.
- **1.0.3** : coche verte dans le menu de l'icône une fois le service en place.
- **1.0.4** : fusion de la branche `fix/copied-files-both-directions` (PR #4 de l'amont, non fusionnée là-bas) : fichiers
  copiés entre machines fiables dans les deux sens, quitter l'appli arrête le partage, moniteurs à l'ouverture de session,
  journal des saccades. Les versions 1.0.2 et 1.0.3 l'avaient perdue par erreur.
- **1.0.5** : copier-coller de fichiers en mode Service. Le cœur (SYSTEM) ne voit pas le presse-papiers de l'utilisateur :
  il demande à la fenêtre (GUI) de lire la liste des fichiers copiés (`shellClipboardFiles`) et de déposer les fichiers
  reçus (`shellPutClipboardFiles`), comme pour le glisser-déposer. Code : `UserShell.cpp`, `CoreIpcServer.cpp`,
  `CoreProcess.cpp`, `ShellIntegrationWindows.cpp`, `FileTransferPlatformWindows.cpp`.
- **1.0.6** : un client cherche de nouveaux fichiers copiés à chaque sortie du curseur (`Client::leave`), sans exiger qu'il
  ne se croie pas propriétaire du presse-papiers : après une réception il se croit propriétaire, et sa copie suivante
  n'était jamais proposée au serveur. Le relais vers la fenêtre journalise sa réponse. Copier-coller de fichiers validé
  dans les deux sens, en mode Service.
- **1.0.7** : le relais presse-papiers vers la fenêtre n'attend plus que 0,8 s ; sans réponse, la fenêtre est laissée
  tranquille 30 s (`UserShell.cpp`), pour qu'une fenêtre figée ne bloque pas le cœur.
- **1.0.8** : côté client, des données de presse-papiers qui arrivent comptent comme un signe de vie du serveur
  (`ServerProxy.cpp`, `resetKeepAliveAlarm`). Avant, un gros presse-papiers (capture d'écran) retardait les keep-alives
  de plus de 3 s : « server is dead », reconnexion, renvoi du presse-papiers, en boucle, curseur figé sur le portable.
- **1.0.9** : sous Windows le presse-papiers n'est envoyé qu'une fois. Les ids 0 (clipboard) et 1 (« sélection » X11)
  désignent le même presse-papiers Windows : on n'envoie plus l'id 1 (`ClientProxy1_6.cpp`, `ServerProxy.cpp`).
- **1.0.10** : interblocage au collage de fichiers reçus. En posant les fichiers, la fenêtre appelle `EmptyClipboard`, qui
  attend que le cœur (ancien propriétaire) traite un message ; au même moment le cœur attendait la réponse de la fenêtre
  (curseur qui ressort aussitôt). Le cœur traite désormais les messages envoyés pendant son attente (`UserShell.cpp`).
- **1.0.11** : entrée « Rechercher des mises à jour » dans le menu Aide et dans le menu de l'icône (`MainWindow.cpp`), qui
  appelle `Updater::checkNow`. Fenêtre masquée, la réponse s'affiche seule (`Updater.cpp`).
- **1.1.0** : nouvelle interface. Menu latéral (`widgets/Sidebar`), page Écrans avec la carte des
  écrans, les conseils en cas de panne et le copier-coller (`HomePage`), réglages en pages (`SettingsPage` accueille les
  dialogues existants, limités à une rubrique par `showOnly`, `showNetworkOnly` et `hideNetwork`), journal en page
  (`LogPage`). Couleurs, icônes et style dans `Theme.cpp` ; réglage `gui/theme` = `system`, `light` ou `dark`. Le titre
  donne la version et son état (`MainWindow::updateTitle`). `MainWindow.ui`, `LogDock` et l'onglet Ordinateurs n'existent
  plus. Le zip contient enfin les traductions
  de l'application (`deskflow_*.qm`) : jusque-là elle restait en anglais quelle que soit la langue.
- **1.1.1** : les pages Application et Réseau ne se croient plus modifiées quand les mises à jour sont automatiques
  (`updateMode=always` manquait dans la liste d'une copie portable, et enregistrer l'effaçait). Page Copier-coller :
  chaque limite est expliquée.
- **1.2.0** : page « Aide et outils » (`widgets/ToolsPage`) à la place du menu, avec l'état des mises à jour et des fenêtres
  administrateur. Bulles d'explication sur les réglages, écrites dans les `.ui` et coupées à 340 px par `ToolTipWrapper`
  (`Theme.cpp`). Alignements : `theme::alignContents`. Nouveau README en français, images dans `docs/images`.
- **1.3.0** : journal lisible. `ActivityLog` traduit les lignes du journal technique en événements (connexions, copies,
  problèmes), `LogPage` les affiche ; il reconnaît le **texte exact** des lignes, donc changer un message du cœur demande
  de l'adapter (tests : `ActivityLogTests`). Les lignes utiles sont passées en INFO. `FileTail` ne garde plus le journal
  du service ouvert : sous Windows, cela empêchait son renommage à 1 Mo. Réglages sans effet masqués ou grisés.
- **1.3.1** : le curseur ne se fige plus ~47 ms en quittant un client. La liste des fichiers copiés est retenue
  par version du presse-papiers (`GetClipboardSequenceNumber`), et demandée à la fenêtre sans attendre
  (`userShell::askClipboardFiles`, `Client::checkCopiedFiles`). Tests : `UserShellTests`.

## Règle d'interface

- Masquer ce qui ne fonctionne pas sous Windows (options X11, touche Meta...), griser ce qui est inactif (coins morts
  quand leur taille est 0). Une option masquée mais déjà activée reste visible, pour pouvoir la couper.

## Points d'attention

- Les gros presse-papiers (images) passent par le même flux TCP que la souris : ils figent le curseur le temps de
  l'envoi. Si le portable « flappe » (`is dead` côté serveur, `server is dead` côté client), regarder d'abord ce que
  contient le presse-papiers du serveur (lignes `bitmap:` et `sent clipboard size=` dans le journal).
- Après la création d'une release, l'API GitHub peut ne pas la lister pendant environ une minute : relancer l'appli
  plus tard pour que le contrôle de 30 s la trouve (sinon le prochain contrôle est dans 24 h).

- En mode Service, tout ce qui touche la session de l'utilisateur (presse-papiers, glisser-déposer, dossiers) doit passer
  par le relais `userShell` vers la fenêtre ; le cœur SYSTEM ne le voit pas. Après une mise à jour, laisser les deux PC
  finir de se relancer avant de tester (le client se reconnecte plusieurs fois).

- **Avant de recompiler, toujours vérifier les branches du fork et les PR ouvertes de l'amont** (`git branch -r`,
  `gh pr list --repo wesleypayton/deskflow-plus`) : le travail utilisé en production peut ne pas être dans `master`.
  Un fork « identique à l'amont » sur `master` ne dit rien des branches de correctifs.

- Ne pas cocher « service » (daemon) avec un démon d'une autre version : il lancerait le cœur d'origine non modifié.
  Passer par le bouton « Enable admin windows support » qui repointe le service vers le bon dossier.
- Un service `Deskflow` (upstream, `Program Files\Deskflow`) peut exister en parallèle : il est indépendant de `DeskflowPlus`.
- Ne jamais commiter de réglages ni de certificats (`settings\`, `*.pem`).
