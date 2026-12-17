# Devex Engine

[![CI](https://github.com/D4EMONDEV/Devex-Engine/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/D4EMONDEV/Devex-Engine/actions/workflows/ci.yml)

Devex est un moteur de jeu open source conçu d'abord pour la 3D, écrit en C++ moderne
et rendu avec Vulkan. Il est distribué sous licence [MIT](LICENSE).

## Direction technique

- C++23 (C++26 en expérimentation), CMake + Ninja, dépendances via vcpkg ;
- Vulkan 1.3 (volk + VMA), shaders Slang, cible de rendu forward+ clustered PBR ; OpenGL 3.3,
  OpenGL ES 3.0 et WebGL2 là où Vulkan 1.3 manque, et WebGPU dans le navigateur qui l'a, qui
  dessinent ce que montre la méthode Compatibility ;
- SDL3 pour la fenêtre et les entrées ; l'éditeur sous Windows et Linux, les jeux exportés pour
  Windows, Linux, Android et le [web](docs/web.md) ;
- scènes en entités + composants, stockées de façon data-oriented ;
- repère Y-up main droite, formats de projet texte `.dvx*` ;
- gameplay en C++ (composants et systèmes) **ou en C#** (.NET hébergé), compilé et rechargé à
  chaud par l'éditeur ; le C# atteint ce que le C++ d'un jeu atteint (composants, mondes, fenêtre,
  terrains, données des assets) ;
- éditeur au style inspiré de Godot : gestionnaire de projets, onglets de scènes, viewport,
  gizmos, [chemins, blocs CSG et grille](docs/level-design.md), [multijoueur](docs/multiplayer.md) et [mode Play dans un processus séparé](docs/editor-play.md) ; il passe sur l'interface des jeux, pour n'avoir qu'un seul système
  d'interface : tous les panneaux, le dock (emplacements, onglets, barres) et les modales le sont,
  l'éditeur lit lui-même le clavier et la souris et décide qui les reçoit, et le renderer compose
  ses images avec le pipeline de cette interface, aux espacements du thème de Godot. Dear ImGui
  n'est plus une dépendance. Quand rien ne bouge, l'éditeur se repose : une image à chaque
  événement, ou toutes les 250 ms, comme le mode basse consommation de Godot ;
- [addons locaux](docs/addons.md) : packages de contenu et de scripts, installation depuis un
  dossier, outils activés par projet et commandes C# dans l'éditeur avec annuler/rétablir ;
- [options du joueur](docs/guide-demarrage-2d-3d.md#options-du-joueur) en C# : fenêtré, sans bords ou plein écran, synchro verticale, limite de FPS, taille de la fenêtre, gardés d'une
  partie à l'autre, et `Time.Scale` pour mettre le jeu en pause ;
- [copies de secours](docs/decisions.md#copies-de-secours--décidé-le-2026-11-05) : ce qui n'est pas enregistré est copié, et proposé après un plantage ;
- [essayer Devex sur une machine](docs/essayer-sur-une-machine.md) : quoi essayer, et un rapport système à joindre aux bugs ;
- [compatibilité des projets](docs/compatibilite.md) : les fichiers des versions passées s'ouvrent,
  un projet dit sa version, prévient et se copie avant d'être repris ;
- traductions comme chez Godot : tables `.csv` (une colonne par langue) éditées dans le panneau
  Translations, échangées avec les traducteurs en `.pot` et `.po` (gettext, Poedit, Weblate), qui
  se lisent aussi tels quels, textes des interfaces traduits d'eux-mêmes, `Localization.Tr` en C#, langue du
  joueur ou du système, polices qui cuisent les caractères de toutes les langues traduites.

Le détail, l'architecture des modules et les jalons sont dans
[docs/decisions.md](docs/decisions.md).

Pour créer un premier jeu, suivre le [guide de démarrage 2D et 3D](docs/guide-demarrage-2d-3d.md) :
captures de l'éditeur, scènes de base, entrées, scripts C#, animations, collisions et export.

Le [guide de Devex Script](docs/script-editor.md) explique la configuration LSP C#/C++, la
complétion, les diagnostics en direct, les définitions, les références et le formatage.

Pour mettre un jeu dans un navigateur, sur itch.io ou ailleurs : [publier sur le web](docs/web.md). Pour un
téléphone ou le Play Store : [publier sur Android](docs/android.md).

Deux références, en anglais comme l'éditeur et l'API, générées depuis le code et vérifiées par les tests : l'[API
C#](docs/reference/csharp.md), type par type, et les [composants](docs/reference/components.md), avec leurs champs et
leurs valeurs par défaut.

## État actuel

- `Devex::Core` : `Result`/`Error`, journal `DEVEX_LOG_*`, assertions, `SlotMap`, `Uuid`,
  hachage XXH64, pool de jobs, profileur (zones nommées par thread, rassemblées par image) ;
- `Devex::Math` : types GLM sous `devex::math`, projection reverse-Z infinie, TRS ;
- `Devex::Platform` : fenêtre, événements et entrées clavier, souris, manette (sources nommées
  pour les actions) et doigts d'un écran tactile (la souris émulée par le premier, ou l'inverse), saisie de texte et presse-papiers, dialogues de fichiers, bibliothèques
  partagées et processus sur SDL3 (barre de titre de libdecor sous GNOME, extensions X11), entrée
  des programmes parmi les applications d'un bureau Linux ;
- `Devex::Reflection` : description des champs des composants (`DEVEX_REFLECT`), listes et
  références d'entités comprises ;
- `Devex::Serialization` : format texte commun des fichiers `.dvx*`, flux binaires ;
- `Devex::Asset` : `AssetId`, maillages (avec leur boîte englobante), textures, matériaux, modèles,
  clips audio, animations, polices (avec leur crénage), thèmes d'interface et courbes, fichiers
  `.dvxasset`, projets `.dvxproj`, paquets de jeux exportés `.dvxpak` ;
- `Devex::AssetImport` : base d'assets (`.dvxmeta`, cache `.devex/`, imports en arrière-plan,
  réimport à chaud), importeurs de textures (BC7/BC5), de `.dvxmat`, de shaders `.dvxshader`
  et de graphes de shaders `.dvxshadergraph` (compilés par le `slangc` livré avec l'éditeur, les
  erreurs des graphes ramenées à leurs nœuds), de modèles glTF, FBX et OBJ
  (ufbx, convertis en mètres et Y-up avec une échelle réglable), de scènes, de sons
  (WAV, FLAC, MP3, Ogg Vorbis), de polices (`.ttf`, `.otf` cuites en atlas de distances), de
  thèmes `.dvxtheme` et de courbes `.dvxcurve` ;
- `Devex::Render` : renderer Vulkan 1.3 (volk, VMA), shaders Slang, shaders des projets à la
  Godot (`spatial`, `canvas_item`, `particles`, `sky`, avec `light()`, un ciel qui éclaire la
  scène, des uniforms changés par le code et des `instance uniform` donnés par chaque objet),
  render graph, PBR
  forward+ clustered avec prépasse de profondeur, culling par tronc de vue et par occlusion sur le
  GPU (profondeur de la frame courante, dessin indirect par lots,
  poses des maillages animés préparées en compute à la demande et partagées entre les passes et
  les caméras d'une frame, limites par os pour éviter les calculs hors champ et ombres,
  niveaux de détail des maillages générés à l'import et choisis par caméra selon leur erreur en
  pixels, avec hystérésis,
  [performances mesurées](docs/performances.md)), ombres en cascades pour
  le soleil et en atlas pour les lumières locales, ciel HDR et IBL, atmosphère physique (ciel bleu,
  couchers rouges, soleil teinté par l'air, brume du lointain) et brouillard de hauteur, sondes de
  réflexion cuites dans
  l'éditeur (correction de parallaxe, fondu entre sondes), volumes d'irradiance cuits en
  harmoniques sphériques avec plusieurs rebonds de lumière, surfaces transparentes triées,
  anticrénelage temporel (historique du ciel reprojeté, vues reprises et changements brusques
  d'exposition réinitialisés), occlusion ambiante en espace écran alignée sur la profondeur, réflexions de l'écran (SSR), bloom,
  exposition automatique,
  tonemapping AgX, table de couleurs, vignette et grain, profondeur de champ physique avec bokeh,
  flou de mouvement des objets et de la caméra, étalonnage (balance des blancs, filtre, contraste,
  saturation) et volumes de post-traitement qui se fondent selon la place de la caméra, terrains
  sculptés et peints dans l'éditeur (LOD continu, couches de matériaux et règles de pente et
  d'altitude, trous, herbe au vent, collisions), particules et rubans (face à la caméra,
  étirés, doux au contact des surfaces, éclairés ou non, triés avec la transparence), sprites
  (simples, découpés en neuf, répétés, retournés, éclairés ou non, triés par couche et par
  ordre), cartes de tuiles en un lot, caméra orthographique, textures filtrées au pixel près,
  rendu dans
  une texture, d'autres caméras dessinées dans des images à elles dans la même image (le jeu à
  côté de la scène dans l'éditeur), sélection sur le
  GPU, contours et lignes d'outils, temps GPU de chaque passe, copies vers le GPU sans attente et
  dans un budget par image ; renderer WebGPU (Dawn) pour le navigateur, qui dessine ce que
  Compatibility montre comme Vulkan, depuis des shaders partagés avec lui, et les shaders des
  projets compilés en WGSL à leur import ;
- `Devex::Scene` : entités à UUID, composants en sparse sets, hiérarchie, `.dvxscene`,
  instanciation de modèles, composants de physique, d'animation et d'interface, cartes de
  tuiles (`Tilemap`, cellules par blocs, tilesets `.dvxtileset`, terrains et collisions dessinées
  par points), éclairage 2D
  (`PointLight2D`, `DirectionalLight2D`, `LightOccluder2D`, `CanvasModulate`), préfabs liés
  (scènes imbriquées avec leurs modifications) ;
- `Devex::Physics` : simulation Jolt Physics des corps rigides, colliders (primitives, maillages,
  déclencheurs) et personnages, couches de collision, requêtes, forces, contacts, interpolation,
  articulations (charnière, glissière, distance, fixe) avec limites, moteurs et rupture ;
- `Devex::Physics2D` : simulation Box2D dans le plan XY des corps rigides 2D, colliders (boîte,
  cercle, capsule, polygone, déclencheurs, à sens unique), collider généré des tuiles et
  personnages « move and slide » (pentes, marches, corniches, plateformes mobiles, poussée),
  requêtes, forces et contacts, partagés avec le C#, et les mêmes articulations qu'en 3D ;
- `Devex::Navigation` : Recast & Detour, maillage de navigation cuit depuis les colliders statiques
  et les terrains, avec leurs reliefs et leurs trous (`.dvxnavmesh`, tuiles compressées),
  agents `NavMeshAgent` qui marchent en foule en s'évitant,
  obstacles `NavMeshObstacle` qui découpent le maillage pendant le jeu, chemins, échantillonnage
  et rayons le long du maillage, partagés avec le C# ;
- `Devex::Audio` : miniaudio, sons spatialisés ou 2D, sources et écouteur dans la scène (sinon la
  caméra principale), lecture ponctuelle par le code, groupes de volume, clips décodés au
  chargement ou pendant la lecture ;
- `Devex::Animation` : clips d'animation importés des modèles glTF et FBX, squelettes faits d'entités,
  `Animator` qui joue un clip avec fondu croisé ou une machine à états `.dvxanimator` (paramètres,
  transitions conditionnelles, arbres de mélange 1D et 2D, états de sprites, couches en
  remplacement ou en ajout sur les os de leur masque), formes des maillages (blend shapes, les morph targets de
  glTF et FBX) mélangées comme des os, cinématique inverse (`TwoBoneIk`, `ChainIk`, `LookAtIk`), root motion
  optionnel, skinning des maillages sur le GPU (compute partagé ou vertex shader) ; tweens de tout
  champ numérique, vectoriel, de couleur ou de rotation
  d'un composant (délai, boucles, aller-retour, séquences), par code ou par le composant
  `Tweener`, avec 22 courbes classiques ou une courbe dessinée (`.dvxcurve`) ; sprites animés
  image par image (`SpriteAnimator` et animations nommées `.dvxframes`) ; `AnimationPlayer`, qui joue les
  animations d'un `.dvxanims` sur n'importe quel champ : portes, menus, cinématiques, avec sons, événements et clips ;
  Niveaux de détail d'animation optionnels dans `Animator` : poses calculées à 15 ou 5 Hz selon
  la distance du spectateur le plus proche, temps, transitions et événements gardés à chaque
  frame ; root motion toujours calculé à chaque frame. Démo `assets/scenes/lods.dvxscene` du sandbox ;
- `Devex::Particles` : émetteurs `ParticleEmitter` simulés sur les workers (émission par seconde,
  par mètre et en salves, formes, gravité, bruit, courbes sur la vie, collisions avec la physique,
  sous-émetteurs, espace du monde ou local) et traînées des particules et des entités
  (`TrailRenderer`) ;
- `Devex::Ui` : interfaces faites d'entités (`Canvas`, `UiRect`, `UiImage`, `UiText`, `UiButton`,
  `UiInput`, `UiSlider`, `UiToggle`, `UiScroll`, `UiLayout`, `UiBinding`, `UiNumberField`,
  `UiColorPicker`, `UiPlot`, `UiLine`, `UiTextArea`, et les commandes tactiles `UiTouchButton` et
  `UiTouchStick`, qui tiennent les actions du projet), placement par ancrages
  et marges puis par conteneurs, texte dessiné à sa taille par FreeType (net, sur des pixels
  entiers) ou tiré d'un atlas de distances signées quand il est contourné ou agrandi, avec
  crénage et texte riche, champs de saisie avec sélection, presse-papiers et mot de passe, curseurs et cases à
  cocher, listes qui défilent en douceur et se découpent avec leur barre de défilement (capsule
  qui s'élargit sous le pointeur), bordures et ombres douces, images en neuf
  parts ou tirées d'un sprite d'atlas, graphes en ligne ou en barres, liaison d'un texte à un champ de composant, thèmes `.dvxtheme` de styles nommés, popups,
  menus et modales (`UiPopup`), menus contextuels au clic droit, infobulles, listes déroulantes,
  séparateurs déplaçables, dépliants, listes virtuelles et tableaux aux colonnes redimensionnables
  et triables, champs numériques glissés ou tapés (sommes comprises), sélecteur de couleur,
  double clic, glisser-déposer (`UiDragSource`, `UiDropTarget`, et depuis les autres
  fenêtres d'un outil), zones de texte colorées par morceaux, surlignées et marquées par ligne,
  en C++ comme en C# (`Ui.SetTextColors`), dessin en une passe après le tonemapping ou dans une image à part
  (les panneaux de l'éditeur), survol, clic et focus au clavier comme à la manette ;
- `Devex::Tools` : interface au thème réglable inspiré de Godot 4 Modern (Inter, JetBrains Mono,
  icônes Lucide), panneaux rangés par un dock aux emplacements de Godot (onglets glissés d'un
  emplacement à l'autre, gardés avec le projet) : arbre de la scène, inspecteur, FileSystem,
  sortie, statistiques, annulation, en
  overlay (F1) ou dans l'éditeur : écrans 2D, 3D et Script au centre de la barre de menus comme
  dans Godot : chaque scène est 2D ou 3D et se voit dans l'écran de son type (l'autre reste vide),
  et les interfaces s'éditent dans l'écran 2D (canevas rendus pour de vrai dans le cadre de la
  caméra du jeu, éléments choisis, déplacés et redimensionnés avec leur thème appliqué ;
  l'inspecteur grise les champs qu'un style écrit et ouvre le thème) et se montrent par-dessus
  l'écran 3D d'une scène 3D,
  fenêtre *Create Entity* / *Add Component* en palette comme le *Create New Node* de Godot
  (composants et préréglages, recherche, catégories, fiche, favoris et récents par projet),
  gestionnaire de projets, arbre de scène (guides fins, entités glissées avant, dans ou après une
  autre, œil, préfab et code au bout des lignes), inspecteur (sections repliables, filtre de
  propriétés et boutons pour tout replier/déplier, nombres glissés
  ou tapés, vecteurs aux axes colorés, sélecteur de couleur maison, assets et entités lâchés sur
  leurs champs, une page par asset avec ses réglages d'import appliqués par *Reimport* comme dans
  Godot), Editor Settings et Project Settings (sections à gauche et filtre comme dans Godot,
  matrice de collision, Input Map dont chaque liaison écoute la prochaine touche), fenêtre Export,
  dialogues New Script, modifications non enregistrées et About, moniteurs de Statistics (une
  courbe par mesure) et Profiler (barres des images, timeline zoomable des zones, arbre des temps
  CPU, passes GPU, mémoire des assets), cadre de l'éditeur (barre de menus et ses menus, barre
  d'état, onglets des scènes que l'on glisse pour les ranger et dont le clic droit ferme les autres
  ou montre le fichier dans FileSystem, barre d'outils de la vue), panneaux
  Animation (timeline qui zoome et défile, événements du clip ajoutés, déplacés et nommés ; pistes et clés
  des `AnimationPlayer`, enregistrées en déplaçant les choses ou par les losanges de l'inspecteur),
  Animator (graphe des états, couches et leurs masques choisis sur le squelette, paramètres
  suivis en direct) et Shader Graph (nœuds des shaders visuels à la Godot, liens, annuler et refaire),
  écran Script (fichiers ouverts, menus File, Edit et Search, recherche, services LSP C#/C++,
  complétion sémantique, diagnostics, définitions, références et formatage, sur
  une zone de texte qui ne place que les lignes en vue), FileSystem et Output déjà écrits
  avec
  `Devex::Ui` (menus contextuels,
  infobulles, modales, listes virtuelles, texte de la sortie choisi et copié à la souris, fichiers
  glissés vers la vue et l'inspecteur, entités lâchées sur un dossier qui deviennent des préfabs,
  fichiers et dossiers créés, supprimés, renommés en place avec F2 et déplacés par un glisser sur un
  dossier ou *Move To...*, leurs UUID gardés ; recherche par mots jusque dans les scripts et
  sous-assets, navigation au clavier, arbre conservé entre les changements),
  fermetures des fenêtres et des onglets avec une croix centrée et une cible plus large,
  onglets de scènes, viewport et sa
  barre d'outils, jeu dans sa propre fenêtre et son propre processus pendant Play (Output, Pause,
  Stop et débogage pilotés par l'éditeur, scène non enregistrée comprise), option Inside Editor
  pour les vues Scene/Game et l'inspection en direct, caméra libre, sélection multiple (Ctrl et Maj dans l'arbre, rectangle dans la
  vue), gizmos et inspecteur sur plusieurs entités, copier, coller et dupliquer par le
  presse-papiers, renommage dans l'arbre, entités masquées dans la vue, matériaux glissés sur les
  objets, préfabs (glisser-déposer, valeurs
  modifiées, Revert, Make Local, Save as Prefab, mise à jour en direct), fichiers de code du projet
  avec éditeur de texte intégré à onglets (coloration syntaxique, numéros de ligne, recherche et
  remplacement, autocomplétion, erreurs de compilation dans la marge), ouverture dans l'IDE,
  *New Script…*, réglages de l'éditeur, aperçu sonore et forme
  d'onde des clips, éditeur de courbes (clés et pentes à déplacer, préréglages, *New Curve*),
  aperçu des particules dans la vue et contrôles de l'émetteur dans l'inspecteur, réglages des
  composants rangés en sections repliables à titres et séparateurs visibles, réglages du viewport
  (taille, épaisseur, couleurs et visibilité des gizmos), grille stable et traits lissés en pixels,
  grille et gizmos 2D dans l'écran 2D, textures
  découpées en sprites dans l'inspecteur ou à la main dans le panneau Sprites, fichiers `.aseprite`
  importés avec leurs images, leurs tags et leurs calques, éditeur des animations
  de sprites (une durée par image), couches de tri du projet, peinture des tuiles dans la vue (pinceau, gomme,
  rectangle, remplissage, pipette, et terrains qui choisissent chaque tuile d'après ses
  voisines, comme ceux de Godot) et inspecteur des tilesets (terrains peints sur les tuiles),
  lumières 2D et occulteurs dessinés dans la vue, masques en boutons numérotés,
  formes de la physique 2D
  dessinées dans la vue, cuisson du maillage de navigation depuis l'inspecteur et son dessin dans
  la vue avec les agents, les obstacles et les chemins ; la cuisson lit les hauteurs et les trous
  du terrain en cours de sculpture,
  volumes du projet, icônes et distances des sources audio, panneau Animation
  avec piste temporelle et images clés, panneau Animator (graphe de nœuds des machines à états,
  suivi en direct pendant le jeu), panneau Shader Graph (une fonction par onglet, nœuds ajoutés
  au clic droit, liens tirés d'un port, code produit montré en lecture seule, nœud choisi réglé
  dans l'inspecteur), panneau Profiler (barres des images, chronologie par
  thread et GPU, tableaux des zones, des passes et de la mémoire des assets) ;
- `Devex::Runtime` : `Application`, boucle à pas fixe, mode éditeur et mode Play (un plantage du
  code du jeu arrête la partie, pas l'éditeur, qui le dit et propose d'enregistrer), modules de jeu
  (composants et systèmes rechargeables à chaud), code C# sur .NET hébergé (composants, systèmes,
  compilation et rechargement à chaud), chargement des maillages et textures en arrière-plan,
  préchargement, changement de scène immédiat ou en arrière-plan avec progression, scènes
  globales persistantes configurables dans Project Settings, actions
  d'entrée du projet (boutons, axes, vecteurs, contextes, réaffectation gardée pour le joueur),
  sauvegardes dans le dossier du joueur (objets réfléchis, scène restaurée, miniature), réglages
  du joueur gardés (volumes, fenêtre, valeurs du jeu), coroutines C++20 (`co_await` du temps, des
  frames, d'une condition ou d'un tween, arrêtées avec leur entité), rendu automatique de la
  scène, export d'un jeu ;
- `Devex.Managed` : l'API C# du moteur (`Component`, `Entity`, `Scene`, `Input`, `Physics`, `Audio`,
  `Animation` (avec ses événements, `OnAnimationEvent` et `OnAnimationFinished`), `Navigation`, `Tween`, `Particles`,
  `Tilemaps`, `Ui`, `Prefabs`, `Assets`, `Materials`,
  `InstanceShaderParameters`, `BlendShapes`, `Saves`, `PlayerSettings`, `Time`, `Log`,
  `Profiler`, maths), les coroutines `async Coroutine` (`Wait.Seconds`, `Wait.Until`, tweens et
  tâches attendus sur le thread du jeu) et les vues des composants du
  moteur, compilée dans `bin/managed` quand le SDK .NET est installé ;
- `Devex::Engine` : tous les modules dans une bibliothèque partagée, `devex-engine.dll` ;
- `devex-editor` : l'éditeur, qui compile et recharge à chaud le code des projets. Sous Windows, il n'ouvre pas de terminal, sauf si **Editor Settings > Compilation > Terminal** le demande. Pour les scripts, `devex-editor-console` est le même programme, dont le terminal attend la fin et lit le code de sortie ;
- `devex-player` : lance un projet hors de l'éditeur, en recompilant d'abord son code s'il est
  périmé, ou le paquet d'un jeu exporté (scène de démarrage, réglages de fenêtre et code du jeu) ;
  le lecteur, les jeux exportés et l'éditeur tiennent un journal dans un fichier et, s'ils
  plantent, y ajoutent la pile d'appels, avec un minidump à côté sous Windows ;
- `devex-bindgen` : outil de build qui génère les vues C# des composants C++ ;
- `samples/sandbox` : le bac à sable, un projet dont le gameplay mêle un module C++ et du C# dans
  `code/` :
  la scène `arena` (scène de démarrage), où un personnage marche, saute, lance des balles et
  renverse des caisses entre rampe, marches, plateforme mobile et zones qui allument des lampes,
  faite en partie de préfabs (`assets/prefabs` : caisse, pyramide de caisses, balle qui laisse
  une traînée, zone de lampe) ; le C# y ajoute des cibles qui comptent les balles reçues, font
  clignoter leur lampe et jaillir des étincelles là où la balle frappe (`code/Target.cs`, avec
  le score), une porte qui s'ouvre quand le joueur approche (`code/Door.cs`), un distributeur de
  caisses (`code/Dispenser.cs`) et un cube qui flotte
  (`code/Bobber.cs`) ; le lanceur C++ et les cibles C# jouent leurs sons, la porte sa source audio,
  le cube flottant émet un bourdonnement spatialisé et une ambiance Ogg tourne en boucle dans le
  groupe Music ; un robot rigué patrouille par le maillage de navigation, au bruit de ses pas
  (des événements de son clip de marche), attend et salue le joueur sans s'arrêter, du bras droit
  et de la tête, par une couche de sa machine à états (`assets/animators/robot.dvxanimator`,
  `code/Robot.cs`), deux
  drones suivent le joueur en se contournant (`code/Follower.cs`), et la porte fermée comme les
  caisses poussées découpent le maillage ; des articulations y tiennent une porte battante sur
  gonds, un pendule et un panneau soudé qu'une balle décroche ; une salle aux miroirs (sol poli,
  mur rouge, boule dorée) se reflète d'elle-même par sa sonde de réflexion, et la lumière y
  rebondit par son volume d'irradiance ; son ciel est une atmosphère physique avec un léger
  brouillard, et T maintenu fait avancer l'heure (Maj+T la recule) jusqu'au coucher du soleil ; le
  regard du joueur a un flou de mouvement, et sur le belvédère un volume de post-traitement
  réchauffe l'image et fait la mise au point sur ce qu'il regarde ; des collines herbeuses aux
  sommets enneigés l'entourent, un terrain à sculpter et peindre dans l'éditeur, sur lequel un
  second robot monte et redescend la colline à l'est de l'arène (`assets/prefabs/robot.dvxscene`) ;
  Tab passe à la scène `platformer`, un jeu de plateformes en pixel art (un chevalier animé qui
  court, au bruit de ses pas, et saute sur un niveau de tuiles simulé par la physique 2D, dont une
  île flottante
  peinte au pinceau de terrain, au soir, sous une torche qui vacille et dont les corniches font
  de l'ombre sur un mur à normal map, traverse les corniches
  par-dessous, pousse des caisses et une porte de pierre suspendue à une charnière, prend une
  plateforme mobile au-dessus de l'eau animée et
  revient au départ s'il y tombe en clignotant de blanc, des pièces qui tournent ramassées par
  déclencheur, de l'herbe que le vent couche par rafales, un
  coucher de soleil qui défile plus lentement, un mur éclairé par une torche,
  `code/Platformer.cs`), d'où Tab mène à la
  scène `sandbox` ; la
  scène `sandbox` (caisse et balises glTF, sphères or et plastique, ciel HDR, plateau tournant dont
  les satellites brillent et dont la caisse flotte par un `Tweener` et la courbe
  `assets/curves/Hover.dvxcurve`, panneaux de verre teinté, jour et nuit en fondu avec N par une
  coroutine C++, feu et fumée sur une balise, fontaine d'étincelles à traînées sur l'autre), qui
  ouvre sur un menu
  principal, un écran de réglages (nom, mot de passe, curseur de volume lié à son étiquette, case
  plein écran, liste déroulante de la difficulté, infobulles, touche de saut à réaffecter et à
  réinitialiser, gardés d'une partie à l'autre, aide
  en texte riche qui défile dans un cadre en neuf parts), un menu de pause appelé par Échap, avec
  un sac dont on glisse les objets d'une case à l'autre, qui sauvegarde la partie (le bouton le
  dit par une coroutine C# qui attend ses fondus) que le menu principal reprend avec sa
  miniature, et un HUD, tous habillés
  par le thème `assets/ui/sandbox.dvxtheme` et pilotés par `code/Menu.cs`.

La scène `assets/scenes/occlusion.dvxscene` du sandbox permet d'observer le culling GPU : trois
écrans cachent un champ de cubes. Ouvrir la scène puis jouer, voler avec WASD, Espace et Ctrl gauche
(Maj gauche accélère), cliquer dans la vue pour tourner à la souris. *Statistics* affiche les
instances testées, hors frustum et cachées ; [les mesures](docs/performances.md) montrent aussi le
coût lorsque rien ne cache les objets.

`assets/scenes/skinning.dvxscene` reprend ce principe avec **96 robots animés** : leurs poses sont
préparées sur le GPU, avec leurs positions précédentes pour l'anticrénelage et des boîtes qui
suivent réellement l'animation. *GPU Skinned Poses* et *GPU Skinned Vertices* dans Statistics
montrent le travail de préparation ; les scripts et l'évaluation des animations restent sur le CPU.

Le SDK Vulkan fournit `slangc`, qui compile les shaders pendant le build ; le build le copie
avec ses bibliothèques dans `bin/slang/`, à côté de l'éditeur, qui s'en sert pour compiler les
`.dvxshader` des projets. Les assets
d'exemple et les données de test sont produits par `scripts/generate_sample_assets.py`.
L'option `--audio-only` régénère seulement les sons ; leur encodage en Ogg, MP3 et FLAC demande
`ffmpeg` dans le `PATH`.

Les tests marqués `[gpu]` ouvrent une fenêtre masquée et nécessitent Vulkan 1.3 : un GPU, ou sous
Linux lavapipe (`mesa-vulkan-drivers`), le Vulkan de Mesa qui dessine sur le processeur, sans écran
grâce au pilote vidéo `offscreen` de SDL :

```bash
SDL_VIDEO_DRIVER=offscreen VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json ctest --preset test-linux-debug --label-regex gpu
```

## Construire

Prérequis : Visual Studio 2026 (C++), CMake 4, Ninja, [vcpkg](https://vcpkg.io) et le
SDK Vulkan. CMake utilise `VCPKG_ROOT` s'il est défini, sinon le `vcpkg` trouvé dans le
`PATH` ; les dépendances sont installées automatiquement au premier `cmake --preset`. Le
[SDK .NET 10](https://dotnet.microsoft.com/download) est facultatif : il n'est nécessaire que pour
écrire du gameplay en C#, et sans lui le moteur se construit et tourne normalement.

Depuis un terminal développeur Visual Studio :

```powershell
cmake --preset x64-debug
cmake --build --preset build-x64-debug
ctest --preset test-x64-debug
```

Sous Linux (Ubuntu 24.04, GCC 14), avec les paquets de développement d'X11 et de ses extensions,
de Wayland, de libdecor et du son qu'installe la CI (`libdecor-0-dev` donne sa barre de titre à la
fenêtre sous GNOME ; sans lui, le build s'arrête) :

```bash
CC=gcc-14 CXX=g++-14 cmake --preset linux-debug
cmake --build --preset build-linux-debug
ctest --preset test-linux-debug --label-exclude gpu
```

Les releases livrent le moteur Android des trois architectures dans `platforms/android` (voir
[publier sur Android](docs/android.md)). Depuis les sources, le moteur et le lecteur (`libmain.so`) se compilent depuis Windows ou Linux avec le
NDK d'Android Studio, que désigne `ANDROID_NDK_HOME` : `android-arm64` pour les téléphones,
`android-arm32` pour ceux dont l'Android est en 32 bits, `android-x86_64` pour l'émulateur d'Android
Studio. Un téléphone en Vulkan 1.3 dessine avec Vulkan ; un autre, en Vulkan 1.1 ou sans Vulkan, avec le
renderer OpenGL, en OpenGL ES 3.0. Une fois ces builds faits à côté de celui de
l'éditeur, **Project > Export Game...** les propose sur la plateforme Android, ou en ligne de commande.
Gradle fait l'APK ou l'AAB, le code C++ du jeu se compile avec le NDK, et `--install` lance le jeu
sur l'appareil branché ou l'émulateur. La première fois, Gradle télécharge ce qu'il lui faut. L'éditeur trouve seul le
SDK, le NDK et Java pour exporter, ou les prend où **Editor Settings > Export** les désigne. Le C#
y tourne avec Mono, que le premier export télécharge de NuGet pour chaque architecture (voir *Le C# sur
Android* dans [docs/decisions.md](docs/decisions.md)).

```powershell
$env:ANDROID_NDK_HOME = "$env:LOCALAPPDATA/Android/Sdk/ndk/<version>"
cmake --preset android-x86_64
cmake --build --preset build-android-x86_64
out\build\x64-release\bin\devex-editor-console.exe --export <Jeu>.dvxproj --platform android --abi x86_64 --install
```

Pour le web, le moteur et le lecteur se compilent en WebAssembly sous Linux (WSL convient), avec
Emscripten 7.0.0 installé par emsdk et désigné par `EMSDK` : `web` sur un thread, `web-threads`
pour **Thread Support**. Ses tests de ce que fait un jeu tournent dans Node. Les releases livrent
ce lecteur avec l'éditeur, dans `platforms/web` : exporter un jeu pour le web ne demande pas de le
construire (voir [publier sur le web](docs/web.md)). Le jeu y dessine avec WebGPU, ou avec WebGL2
dans un navigateur qui n'a pas WebGPU. Le build Debug de Windows contient aussi le renderer WebGPU,
par Dawn, dont des tests comparent les images à celles de Vulkan, comme celles d'OpenGL.

```bash
source "$EMSDK/emsdk_env.sh"
cmake --preset web
cmake --build out/build/web
ctest --test-dir out/build/web --label-exclude "gpu|noweb"
```

Chaque push sur `main` ou `ci` est construit et testé par GitHub Actions (Windows et Linux, Debug
et Release ; Android arm64 construit seulement ; le web, avec et sans threads, testé dans Node) : voir [.github/workflows/ci.yml](.github/workflows/ci.yml) et l'onglet *Actions* du
dépôt. Sous Linux, les tests marqués `[gpu]` y tournent sur lavapipe, et le bac à sable, exporté par
le moteur empaqueté, est joué dans une Ubuntu 24.04 vierge ; sous Windows, ils se lancent
localement avec `ctest`.

Les exemples complets des sections 5 et 6 de [KNOWLEDGE.md](KNOWLEDGE.md) et les scripts du guide
de démarrage sont compilés avec les tests, avec les avertissements traités comme erreurs (le C#
demande le SDK .NET 10). La cible `devex_documentation_examples` les compile seuls ; le label
CTest `documentation` vérifie le projet CMake documenté et leur comportement sans GPU.

Les lecteurs de terrains, de maillages cuits et de scènes sont aussi éprouvés sur des fichiers
corrompus et par des mutations déterministes à chaque build de CI (label `corrupt`). Le preset
`linux-fuzz` ajoute trois cibles libFuzzer avec ASan et UBSan pour les campagnes longues sans GPU :
voir [docs/fuzzing.md](docs/fuzzing.md).

## Télécharger le moteur

Les versions publiées sont sur la page [Releases](https://github.com/D4EMONDEV/Devex-Engine/releases) : un installateur
ou un zip pour Windows, et une archive pour Linux. Ce qui change de l'une à l'autre est dans le
[journal des versions](CHANGELOG.md), et la façon de les préparer dans [docs/publier-une-version.md](docs/publier-une-version.md).

Pour la toute dernière version du code, chaque exécution de la CI garde 30 jours le moteur en Release, prêt à lancer : dans l'onglet
*Actions*, ouvrir une exécution réussie et prendre `devex-windows-x64` ou `devex-linux-x64` (un
`.tar.gz` à extraire, vérifié complet avant d'être gardé par `scripts/check_engine_package.sh`), et,
pendant 14 jours, `sandbox-linux-x64`, le bac à sable exporté pour Linux, à essayer sur d'autres
machines. Le dossier contient l'éditeur et le lecteur (`bin/`), les en-têtes et le
paquet CMake qui compilent le code C++ des jeux sans les sources du moteur. Le même dossier se
produit depuis un build avec `cmake --install out/build/x64-release --prefix <dossier>`.

Il faut un pilote graphique avec Vulkan 1.3 et 256 octets de push constants, ce qu'offrent les GPU
de bureau ; le SDK .NET 10 pour le code C# des jeux ; pour leur
code C++, Visual Studio (outils C++), CMake et Ninja sous Windows, `cmake`, `ninja-build` et
`g++-14` sous Linux. Sous Windows, le runtime C++ est fourni à côté des programmes. Sous Linux,
il faut Ubuntu 24.04 ou plus récent (glibc 2.38) et `libvulkan1` : lancer `bin/devex-editor`, qui
s'inscrit parmi les applications du bureau (nom et icône dans le dock). Sous GNOME, sa barre de
titre vient de libdecor et de son greffon GTK, installés avec le bureau d'Ubuntu ; `addr2line`
(binutils) nomme les appels du rapport d'un plantage. L'éditeur tourne sous Ubuntu 26.04 (GNOME 50,
Wayland).

Les programmes sont produits dans `out/build/x64-debug/bin` ; dans l'arène du bac à sable, un clic
capture la souris, ZQSD (WASD) ou le stick gauche marchent, le stick droit regarde, Maj court,
Espace ou le bouton du bas saute (ce sont les actions du projet), un clic lance une balle, C passe à
la caméra libre, T maintenu fait avancer l'heure du jour et Échap libère la souris :

```powershell
out/build/x64-debug/bin/devex-editor.exe                                # gestionnaire de projets
out/build/x64-debug/bin/devex-editor.exe samples/sandbox/Sandbox.dvxproj
out/build/x64-debug/bin/devex-player.exe samples/sandbox/Sandbox.dvxproj
```

Le journal range chaque message dans une catégorie (`render`, `asset`, `build`, `game`...) ; la
variable `DEVEX_LOG` ou l'option `--log-level` choisissent ce qu'il garde, pour tout et par
catégorie : `--log-level info,build=warning` cache la sortie des compilateurs,
`DEVEX_LOG=debug,render=trace` montre tout du renderer.

*Project > Export Game…* produit un dossier qui tourne seul : l'exécutable du jeu, son paquet
d'assets, son code et les bibliothèques du moteur. Un export en Release demande un build Release du
moteur (`cmake --build --preset build-x64-release`). La même chose sans fenêtre :

```powershell
out/build/x64-debug/bin/devex-editor-console.exe --export samples/sandbox/Sandbox.dvxproj
samples/sandbox/export/windows/Sandbox.exe
```

Sous Linux, le jeu va dans `export/linux`, avec `<Jeu>.desktop` et `<Jeu>.png` pour l'installer
dans un bureau, et s'inscrit lui-même parmi les applications à son lancement (case *Linux Desktop
Entry* des réglages du projet). `scripts/play_exported_game.sh` le joue quelques secondes sans écran
et liste ce qu'il prend au système :

```bash
out/build/linux-release/bin/devex-editor --export samples/sandbox/Sandbox.dvxproj
samples/sandbox/export/linux/Sandbox
```

Un jeu exporté pour Linux ne lie que la glibc et la bibliothèque C++ de GCC 14 (`libstdc++6`,
Ubuntu 24.04 ou plus récent) ; il charge à son lancement le chargeur Vulkan (`libvulkan1`, 1.3 ou
plus récent) et un pilote Vulkan 1.3, puis ce que le bureau a déjà : Wayland ou X11, libdecor, le son (PulseAudio,
PipeWire ou ALSA). Son .NET est livré avec lui, sans ICU. Il demande la glibc de la machine dont le
moteur l'a exporté : 2.39 depuis le moteur de la CI (Ubuntu 24.04), 2.43 depuis une Ubuntu 26.04.
Pour qu'un jeu tourne sur le plus de systèmes, l'exporter avec le moteur construit sur le plus
ancien, celui de la CI.

À l'ouverture d'un projet qui a un dossier `code/`, l'éditeur le compile en arrière-plan (Visual
Studio avec ses outils C++ est nécessaire, trouvé automatiquement), puis le recompile et le
recharge à chaque fichier enregistré, même pendant une partie. Après une mise à jour du moteur,
l'accueil signale *Code update required* ; *Update & Edit* reconstruit automatiquement le module
dans un nouveau cache en conservant les sources et les scènes. Play attend une compilation réussie.
Le code d'un jeu déclare des composants et des systèmes :

```cpp
struct Spinner { float speed = 1.0f; };
DEVEX_DECLARE_REFLECTION(Spinner);
DEVEX_REFLECT(Spinner) { type.field("speed", &Spinner::speed); }

void spin(devex::runtime::SystemContext& context)
{
    for (auto [entity, spinner, transform] : context.scene.view<Spinner, devex::scene::Transform>())
    {
        transform.rotation = devex::math::angleAxis(spinner.speed * float(context.delta.count()),
                                                    devex::math::Vec3{0, 1, 0}) * transform.rotation;
    }
}

DEVEX_GAME_MODULE(game)
{
    game.component<Spinner>();
    game.system("Spin", devex::runtime::SystemPhase::Update, &spin);
}
```

Le même composant en C# : un fichier `.cs` dans `code/` suffit, l'éditeur écrit le projet .NET,
compile avec le SDK .NET 10 et recharge à chaud. Les champs publics sont enregistrés dans la scène
et édités dans l'inspecteur, comme ceux d'un composant C++ ; *Add Component > New Script…* crée le
fichier, l'ouvre dans l'IDE et ajoute le composant dès qu'il compile :

```csharp
using Devex;

public class Spinner : Component
{
    // En radians par seconde, affiché en degrés dans l'inspecteur.
    [Angle]
    public float Speed = 1.0f;

    public override void Update(float delta)
    {
        Transform.Rotation = Quat.AngleAxis(Speed * delta, Vec3.Up) * Transform.Rotation;
    }
}
```

Un projet peut mélanger les deux : le C++ et le C# tournent dans la même frame, sur la même scène,
et le C# voit les composants C++, ceux du moteur comme ceux du jeu, par des vues générées :

```csharp
public class Target : Component
{
    public Entity Lamp;          // une autre entité, choisie dans l'inspecteur
    public List<Vec3> Spots = []; // une liste, éditée dans l'inspecteur
    public int Hits;

    public override void OnCollisionEnter(Entity other)
    {
        if (other.Has<Ball>())   // Ball est un composant C++ du jeu
        {
            ++Hits;
            Lamp.Get<PointLight>().Intensity = 6000.0f;   // un composant du moteur, changé sur place
            Prefabs.Instantiate(Assets.Find("res://assets/prefabs/crate.dvxscene")!.Value, Spots[0]);
        }
    }
}
```

Pour déboguer le C#, *Project > C# Debugging...* donne le processus auquel attacher Visual Studio,
Rider ou VS Code, et peut faire attendre Play jusqu'à ce qu'un débogueur soit attaché. Un jeu exporté
qui contient du C# emporte son runtime .NET, sans rien à installer chez le joueur.

Dans l'éditeur : clic gauche pour sélectionner, Q / W / E / R pour sélectionner, déplacer, tourner
ou mettre à l'échelle (Ctrl aimante), clic droit maintenu + ZQSD pour voler, Alt + clic gauche pour
tourner autour, F pour cadrer, Ctrl+S pour enregistrer la scène, Ctrl+N / Ctrl+W pour ouvrir ou
fermer un onglet de scène et F5 pour jouer dans une fenêtre séparée (F7 suspend, F8 arrête depuis
l'éditeur). Le choix Separate Process / Inside Editor se trouve dans *Editor Settings > Compilation > Play* ;
voir [les commandes et le débogage](docs/editor-play.md). Le thème, l'échelle et les polices se
règlent dans *Editor > Editor Settings*. Le préréglage **Godot 4 Modern** reprend les gris neutres
et l'accent bleu du thème Modern ; il est proposé par défaut aux nouvelles préférences. Les
couleurs et l'échelle déjà enregistrées sont conservées. `devex-editor <projet> --screenshot image.png` écrit une
image de la fenêtre une fois le projet chargé, puis quitte ; `--profile rapport.txt` y écrit le
temps moyen d'une frame, zone par zone, sur le CPU et le GPU.

Les polices (Inter, Noto Sans, JetBrains Mono : SIL OFL 1.1) et les icônes (Lucide : ISC) de l'éditeur sont
dans `third_party` avec leurs licences, comme ufbx (MIT ou domaine public), qui lit les fichiers FBX
et OBJ. Les lettres sont dessinées par FreeType (FreeType License), que vcpkg fournit. La compilation
rassemble dans `bin/licenses` la licence de tout ce qui est livré, ces bibliothèques de vcpkg comprises, et
chaque jeu exporté emporte celles de ce qu'il contient.

Avec Visual Studio en français sans le pack de langue anglais, la configuration fait passer le
compilateur par un petit lanceur qui traduit ses notes `/showIncludes` pour Ninja (voir
[docs/decisions.md](docs/decisions.md), section *Code C++*) ; un build configuré avant cette
correction doit être reconfiguré puis reconstruit une fois entièrement.

## Règle de conception

Chaque système est un module CMake (`Devex::<Module>`, une bibliothèque d'objets) avec son API
publique sous `engine/include/devex/<module>/` et son implémentation privée sous
`engine/src/<module>/` ; tous forment la bibliothèque partagée `Devex::Engine`, que lient les
programmes, les tests et les jeux. Le projet `samples/sandbox` sert à intégrer et observer le
système ; les tests protègent son comportement indépendamment du rendu.
