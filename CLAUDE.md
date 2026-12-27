# Deskflow Plus Files (fork pinkfloydFR)

Fork de `wesleypayton/deskflow-plus` (basé sur Deskflow 1.27), branche `master`.
Dépôt : `pinkfloydFR/deskflow-plus-files` (nommé `deskflow-plus` jusqu'à la 1.3.1). Répondre à l'utilisateur en français.

## Contexte

- Serveur : « COLOSSUS » (`D:\_System\DeskflowPlus`). Client : portable « PC-BARO » (`D:\_Outils\deskflow-plus-portable`),
  en Ethernet 2,5 Gb/s, pas en Wi-Fi.
- Les deux utilisent une **copie portable** avec le service Windows `DeskflowPlus`.
- L'utilisateur veut : démarrage discret près de l'horloge, contrôle des fenêtres admin, mises à jour automatiques.

## Règles

- **Demander l'accord de l'utilisateur avant de publier.**
- Ne jamais commiter de réglages ni de certificats (`settings\`, `*.pem`).
- Avant de recompiler, vérifier les branches du fork et les PR de l'amont (`git branch -r`,
  `gh pr list --repo wesleypayton/deskflow-plus`) : un correctif utilisé en production peut ne pas être dans `master`.
- Interface : masquer ce qui ne fonctionne pas sous Windows, griser ce qui est inactif. Une option masquée mais déjà
  activée reste visible, pour pouvoir la couper. Textes : source en anglais (`tr()`), français avec « vous ».

## Fonctionnement propre au fork

**Démarrage** (`MainWindow.cpp`, `Messages.cpp`) : la fenêtre est toujours masquée au lancement. Tant qu'elle l'est, aucune
popup : les erreurs vont dans le journal ou en bulle près de l'horloge.

**Fenêtres admin = mode Service** (`processMode=0`, `daemon/elevate=true`) : seul un cœur lancé par le service peut les piloter.
- Le service et l'appli doivent être du **même build** (sinon « daemon ipc version mismatch »).
- `isAdminServiceReady()` : le service existe et pointe vers le dossier courant. Sinon, une bulle propose de l'installer
  (`installAdminService()`, une invite UAC). Même chose si le dossier est déplacé.
- Le service `Deskflow` de l'amont (`Program Files\Deskflow`) est indépendant.

**Relais `userShell`** : le cœur tourne en SYSTEM et ne voit pas la session de l'utilisateur. Presse-papiers, glisser-déposer
et dossiers passent par la fenêtre (`UserShell.cpp`, `CoreIpcServer.cpp`, `CoreProcess.cpp`, `ShellIntegrationWindows.cpp`).
- Le cœur ne doit pas attendre la fenêtre sur son fil principal : le curseur se fige. S'il attend quand même, il doit
  traiter les messages reçus, sinon interblocage avec `EmptyClipboard`.
- La liste des fichiers copiés est retenue par version du presse-papiers (`GetClipboardSequenceNumber`).

**Presse-papiers** : il passe par le même flux TCP que la souris, donc une grosse image fige le curseur. Côté client, les
données reçues comptent comme un signe de vie du serveur. Sous Windows, seul l'id 0 est envoyé (l'id 1 est le même).

**Noms** : l'application s'appelle « Deskflow Plus Files » (`kDisplayName`). Gardent « Deskflow Plus » (`kAppName`), car les
copies installées s'y repèrent : le service `DeskflowPlus`, les dossiers `AppData` et `ProgramData`, la clé de registre.
Ne pas changer non plus les textes de `Discovery.cpp` : ils sont échangés entre les PC.

**Copie portable** : reconnue à la présence de `settings\Deskflow Plus Files.conf` à côté de `deskflow.exe`. L'ancien
`Deskflow Plus.conf` est renommé au premier lancement (`SettingsMigration.cpp`). Tout est dans `settings\`.
Sans `settings\tls\`, il faut réassocier les deux machines.

**Mises à jour** (`Updater.cpp`, `UpdateRelease.cpp`, `DaemonUpdater.cpp`) : releases de ce fork (`kUrlReleases`).
- Le service télécharge le zip portable, vérifie son SHA-256, remplace les fichiers sauf `settings\` et relance l'appli.
  Sans service, l'appli ouvre seulement la page de la release.
- Contrôle 30 s après le lancement, puis toutes les 24 h. Réglages : `gui/updateMode` (`ask`, `always`, `never`),
  `gui/updateTestBuilds`.
- Un build de version plus basse que la dernière release se met à jour vers elle.

**Interface** : `Sidebar` (menu), `HomePage` (carte des écrans), `SettingsPage` (accueille les dialogues, limités à une
rubrique), `ToolsPage` (aide et outils), `LogPage` (journal), dans `src/lib/gui/widgets`. Style, icônes et bulles : `Theme.cpp`.

**Journal** : `ActivityLog` traduit les lignes techniques en événements d'après leur **texte exact**. Changer un message du
cœur oblige à l'adapter (`ActivityLogTests`). `FileTail` ne garde pas le fichier ouvert, sinon Windows ne peut pas le renommer.

## Compiler et tester

- Chaîne d'outils : `E:\____MESDEVS\MyDeskflow`. Application : `D:\Temp\build2.bat`, sortie dans `D:\Temp\dfp-build\bin`
  (les 3 DLL OpenSSL doivent y être : `legacy.dll`, `libcrypto-3-x64.dll`, `libssl-3-x64.dll`).
- Outils de test dans `D:\Temp\dfp-outils` (hors dépôt) : `buildtests.bat all` compile dans `D:\Temp\dfp-tests`, puis `checks.ps1`
  lance tests, captures d'écran et relecture des vrais journaux. Attendu : aucun échec et « TOTAL modified 0 ».
- `MSWindowsClipboardTests` échoue parfois sur COLOSSUS (presse-papiers occupé) et remplace le contenu copié.
- Traductions : compléter le dictionnaire de `fr.py`, compiler, `python -X utf8 fr.py translations/deskflow_fr.ts`
  (« missing [] »), recompiler. Ne commiter que `deskflow_fr.ts`, le build modifie les autres.

## Publier

1. Commiter, puis tag annoté `plus-vX.Y.Z` : la version de l'appli vient du tag (4e nombre = commits depuis).
2. `ninja -t clean` dans `dfp-build` (sinon l'ancienne interface peut rester), puis `build2.bat` : version `X.Y.Z.0`.
3. `deploy\windows\make-portable-zip.ps1 -BinDir D:\Temp\dfp-build\bin -Version X.Y.Z -OutDir D:\Temp\dfp-release`.
   Comparer au zip précédent : mêmes fichiers, 10 `deskflow_*.qm`, aucun `.pem`.
4. `git push origin master plus-vX.Y.Z`, puis `gh release create plus-vX.Y.Z <zip> --repo pinkfloydFR/deskflow-plus-files
   --title "Deskflow Plus Files X.Y.Z" --notes-file <notes>`. Nom exact : `deskflow-plus-files-X.Y.Z-win-x64-portable.zip`.
   **Joindre aussi une copie nommée `deskflow-plus-X.Y.Z-win-x64-portable.zip`** tant qu'un PC est en 1.3.1 ou moins : ces
   versions ne reconnaissent que ce nom.
5. Vérifier que le `digest` en ligne est celui du zip local. L'API peut mettre une minute à lister la release.

## Dépannage

- Journaux : `settings\deskflow-daemon.log` (et `.log.1`) sur chaque PC.
- Connexion qui tombe en boucle (`is dead`, `server is dead`) : regarder d'abord le presse-papiers du serveur (lignes
  `bitmap:` et `sent clipboard size=`).
- Les alertes « mouse stutter » d'avant la 1.3.0 sont souvent fausses après un passage du curseur.
- Après une mise à jour, laisser les deux PC finir de se relancer : le client se reconnecte plusieurs fois.

## Versions (détails dans `git log` et les releases)

- **1.0.2 à 1.0.4** : démarrage réduit, service en un clic, mises à jour portables, fusion de la PR 4 de l'amont.
- **1.0.5 à 1.0.11** : copier-coller de fichiers en mode Service, presse-papiers fiable, recherche de mises à jour.
- **1.1.0, 1.1.1** : nouvelle interface, thème clair ou sombre, traductions dans le zip.
- **1.2.0** : page Aide et outils, bulles d'explication, README en français.
- **1.3.0** : journal lisible, réglages sans effet masqués ou grisés.
- **1.3.1** : le curseur ne se fige plus en quittant un client. À valider entre les deux PC.
- **1.4.0** : nouveau nom, Deskflow Plus Files (application, dépôt, fichier de réglages, zip).
