# Décisions fondatrices de Devex

Ce document fixe les choix structurants du moteur. Chaque décision peut être révisée,
mais seulement explicitement ici : le code suit ce document, pas l'inverse.

## Résumé

| Sujet                    | Décision                                                           |
| ------------------------ | ------------------------------------------------------------------ |
| Priorité                 | Runtime d'abord, le bac à sable est le premier « jeu »             |
| Liaison du moteur        | Une DLL `devex-engine` partagée par programmes, tests et jeux      |
| Plateformes              | Windows x64 d'abord, code portable (aucun Win32 hors `platform`)   |
| Licence                  | MIT                                                                |
| Modèle de scène          | Hybride : entités + composants visibles, stockage ECS contigu      |
| Fenêtre / entrées        | SDL3                                                               |
| Bureaux Linux            | SDL3 avec libdecor et les extensions X11, entrée `.desktop`        |
| Android                  | Export arm64 par Gradle, textures ASTC, C++ et C# (Mono)            |
| Graphique                | Vulkan 1.3 minimum, API C + volk + VMA, sans RHI pour l'instant    |
| Shaders                  | Slang → SPIR-V                                                     |
| Architecture de rendu    | Forward+ clustered avec prépasse, PBR métal-rugosité (GGX)         |
| Gameplay                 | C++ (DLL rechargeable) et C# (.NET hébergé), au choix, ensemble    |
| Format source            |  Texte maison lisible, extensions `.dvx*`, binaire cooké à l'export|
| Import 3D                | glTF 2.0 (fastgltf), FBX et OBJ (ufbx), convertis au repère moteur |
| UI éditeur               | L'UI des jeux (`Devex::Ui`), qui a remplacé Dear ImGui              |
| Modules C++              | Headers classiques                                                 |
| Erreurs                  | `std::expected`, pas d'exceptions dans le moteur                   |
| Dépendances              | vcpkg en mode manifeste (`vcpkg.json`)                             |
| Maths                    | GLM derrière `devex::math`                                         |
| Coordonnées              | Y-up, main droite, -Z avant, 1 unité = 1 mètre                     |
| Tests                    | Catch2 v3 via CTest                                                |
| Intégration continue     | GitHub Actions, Windows et Linux, Debug et Release ; `[gpu]` sur lavapipe sous Linux |
| Boucle de jeu            | Pas fixe (60 Hz par défaut) + mise à jour variable par frame       |
| Point d'entrée           | Le moteur possède la boucle, le jeu dérive de `Application`        |
| Entrées                  | État interrogeable + événements, clavier, souris et manettes       |
| Actions d'entrée         | Dans les réglages du projet, contextes activables, réaffectation   |
| Sauvegardes              | Objet réfléchi + scène + miniature, texte dans le dossier du joueur |
| Réglages du joueur       | Volumes, fenêtre et valeurs du jeu, gardés et appliqués par le moteur |
| Tweens                   | Tout champ d'un composant, par code ou `Tweener`, courbes dessinées |
| Coroutines               | `co_await` en C++, `async Coroutine` en C#, reprises pendant Update |
| Particules               | Simulées sur le CPU en parallèle, réglages dans `ParticleEmitter`  |
| Rendu des particules     | Billboards, étirées, traînées en ruban, triées avec la transparence |
| Sprites                  | Découpés à l'import de la texture, dessinés dans le rendu 3D       |
| Animation des sprites    | Asset `.dvxframes` d'animations nommées, joué par `SpriteAnimator` |
| Animation des champs     | `AnimationPlayer` de Godot : fichier `.dvxanims` partagé, clés sur n'importe quel champ |
| Cinématique inverse      | `TwoBoneIk`, `ChainIk` et `LookAtIk`, sur ce que montre l'image, par-dessus l'animation |
| Morph targets            | Formes par nom sur les renderers, mélangées comme des os, calculées sur le CPU quand elles changent |
| Tri 2D                   | Couches de tri nommées du projet, ordre, puis distance ; `YSort` par la hauteur |
| Caméra 2D                | `Camera2D` de Godot à côté d'une `Camera` : suivi, marges, limites, secousses |
| Parallaxe                | `Parallax2D` de Godot, répété d'après ce que voit la caméra        |
| Lignes et polygones 2D   | `Line2D` et `Polygon2D`, en morceaux dessinés par le shader des sprites |
| Type de scène            | 2D ou 3D, écrit dans le fichier (`kind`), comme la racine de Godot |
| Écrans 2D et 3D          | Une scène se voit dans l'écran de son type, l'autre écran est vide |
| Interfaces dans l'éditeur | Éditées dans l'écran 2D, montrées dans l'écran 3D d'une scène 3D  |
| 2.5D                     | Une scène 3D : sprites et maillages ensemble dans l'écran 3D       |
| Caméra orthographique    | `Camera::projection`, profondeur inversée entre deux plans          |
| Filtrage des textures    | Réglage d'import, un sampler par texture à côté du tableau bindless |
| Tuiles                   | Composant `Tilemap`, cellules par blocs de 16×16 dans la scène     |
| Tilesets                 | Asset `.dvxtileset` : sprite, collision, animation, données par tuile |
| Peinture des tuiles      | Panneau **Tiles** sous la vue, un trait par annulation              |
| Formes des cellules      | Carrés, losanges, carrés décalés, hexagones : réglage du tileset    |
| Calques d'une carte      | Une `Tilemap` par calque, comme les `TileMapLayer` de Godot 4.3     |
| Terrains des tuiles      | Ensembles de Godot 4, bits peints sur les tuiles, Connect ou Path   |
| Éclairage 2D             | Lumières 2D de Godot, ombres en distances par direction, CanvasModulate |
| Physique 2D              | Box2D 3.1 (MIT), module `Physics2D`, à côté du monde 3D            |
| Articulations            | Entités à part comme Godot : charnière, glissière, distance, fixe, cassables |
| Corps 2D                 | `RigidBody2D` + colliders 2D (boîte, cercle, capsule, polygone)    |
| Collisions des tuiles    | `TilemapCollider2D` : rectangles fusionnés, corniches et polygones par points |
| Personnages 2D           | `CharacterController2D` « move and slide » sur le mover de Box2D   |
| Navigation               | Recast & Detour (zlib), module `Navigation`, foule de DetourCrowd  |
| Maillage de navigation   | Asset `.dvxnavmesh` cuit dans l'éditeur depuis les colliders statiques et les terrains |
| Agents                   | Composant `NavMeshAgent`, destinations données par le code         |
| Obstacles mobiles        | `NavMeshObstacle` (boîte, cylindre) découpe les tuiles pendant le jeu |
| Clavier                  | `Key` = position physique (WASD devient ZQSD en AZERTY)            |
| Présentation             | VSync (FIFO) par défaut, Mailbox/Immediate en option               |
| Thread de rendu          | Thread principal, rendu découplé par un instantané `RenderWorld`   |
| Redimensionnement        | Rendu continu pendant le redimensionnement modal de Windows        |
| Passes de rendu          | Render graph léger : barrières calculées, images transitoires      |
| Compilation des shaders  | Au build par `slangc`, fichiers `.spv` à côté de l'exécutable      |
| Shaders des projets      | `.dvxshader` : structure de Godot, syntaxe Slang, compilés à l'import |
| Graphes de shaders       | `.dvxshadergraph` changé en code de shader à l'import, panneau du bas |
| Shaders pilotés par le code | `setShaderParameter` sur le matériau partagé, `instance uniform` par renderer |
| Accès aux données GPU    | Bindless + vertex pulling par buffer device address                |
| Projection               | Reverse-Z, far plane infini                                        |
| glTF                     | Modèle (hiérarchie de nœuds) et sous-assets importés par la base   |
| Stockage ECS             | Sparse sets maison, un tableau contigu par type de composant       |
| Réflexion                | Enregistrement explicite (`DEVEX_REFLECT`) en attendant C++26      |
| Identité des entités     | UUID par entité dans les fichiers, handle générationnel en mémoire |
| Références d'assets      | `AssetId` (UUID) dès maintenant, primitives à UUID réservés        |
| Premiers outils          | Module `Tools` + overlay (F1), réutilisable par le futur éditeur   |
| Éditeur                  | Mode du runtime : `devex-editor`, ou un jeu lancé dans l'éditeur   |
| Mode Play                | Copie de la scène, la scène et le jeu côte à côte, Pause et pas à pas |
| Vues du renderer         | `RenderWorld::views` : d'autres caméras, chacune dans sa soumission |
| Sélection à la souris    | Identifiants d'objets lus sur le GPU, icônes des lumières sur CPU  |
| Gizmos                   | Maison : déplacement, rotation, échelle, local/global, magnétisme  |
| Projets dans l'éditeur   | Gestionnaire de projets dans une fenêtre compacte, ou argument     |
| Scènes                   | Assets importés (`AssetId`), ouvertes et enregistrées par l'éditeur |
| Sélection                | Multiple : Ctrl et Maj dans l'arbre, rectangle dans la vue         |
| Copier-coller d'entités  | Texte `[entities]` du presse-papiers système, UUID neufs au collage |
| Visibilité dans l'éditeur | Œil par entité, vue de l'éditeur seulement, gardé par projet      |
| Code de jeu              | Composants et systèmes dans un module de jeu (DLL) par projet      |
| Compilation du jeu       | Par l'éditeur (CMake, en arrière-plan) à chaque modification       |
| Rechargement du jeu      | Composants conservés en texte, en édition comme en Play            |
| Lancement autonome       | `devex-player Projet.dvxproj` : scène de démarrage et code du jeu  |
| Bac à sable              | Projet d'exemple `samples/sandbox`, son gameplay dans `code/`      |
| Composition de l'éditeur | Couche d'interface sur le swapchain, images lues par des lots      |
| Fenêtres de l'éditeur    | Dock dans la fenêtre principale seulement                          |
| Thème de l'éditeur       | Inspiré de Godot, dérivé d'une base, d'un accent et d'un contraste |
| Polices                  | Inter (interface), JetBrains Mono (code), FreeType, distances      |
| Icônes                   | Lucide (SVG) dessinées en images, colorées par type d'objet        |
| Scènes ouvertes          | Onglets, chacun avec son historique, sa sélection et sa caméra     |
| Couleurs de l'interface  | Mélangées en espace d'affichage (vue UNORM de la swapchain)        |
| Barre de titre           | Native : sombre et à la couleur du thème sous Windows, libdecor sous GNOME |
| Annulation               | Commandes basées sur la réflexion (UUID, composant, champ, valeurs) |
| Base d'assets            | `.dvxmeta` versionné à côté de chaque source, cache `.devex/` local |
| Sous-assets              | UUID listés dans le `.dvxmeta`, retrouvés par clé à la réimportation |
| Cache d'import           | Artefacts binaires `.dvxasset` = format chargé par le jeu          |
| Fichiers modifiés        | Dossier `assets/` surveillé (efsw), réimport et remplacement à chaud |
| Exécution des imports    | Pool de jobs `core::JobSystem`, en arrière-plan                    |
| Chargement des assets    | Maillages et textures lus sur les workers, remplaçants en attendant |
| Envoi au GPU             | Copies dans les commandes de l'image, budget par image, sans attente |
| Scènes des jeux          | Chargement en arrière-plan avec progression, ou immédiat           |
| Textures                 | BC7 (couleurs, données) et BC5 (normales) à l'import, via basisu   |
| Modèles dans une scène   | Copie d'entités ; préfabs liés dans un jalon dédié                 |
| Matériaux                | Paramètres PBR glTF ou shader du projet ; sous-assets + `.dvxmat`  |
| Textures côté GPU        | Bindless : un descriptor set global, une table de matériaux        |
| Unités de lumière        | Physiques : lux, lumens, nits, exposition EV100, kelvins           |
| Lumières                 | Directionnelle, ponctuelles et spots en clusters calculés sur CPU  |
| Ombres                   | Cascades (CSM, 4 × 2048²) pour la lumière directionnelle           |
| Lumière indirecte        | Ciel HDR équirectangulaire, IBL précalculée sur GPU                |
| Ciel                     | Atmosphère de Hillaire en tables GPU, brouillard de hauteur        |
| Exposition               | Manuelle ou automatique (mesure GPU, adaptation CPU)               |
| Tonemapping              | AgX par défaut, Khronos PBR Neutral, ACES                          |
| Objectif                 | Profondeur de champ physique (bokeh), flou de mouvement de McGuire |
| Volumes de post-traitement | Composant `PostProcessVolume`, réglages surchargés un à un, fondus |
| Terrains                 | Hauteurs en texture, LOD continu de Strugar (CDLOD), herbe en brins |
| Réglages d'environnement | Composant `Environment`, exposition sur le composant `Camera`      |
| Tangentes                | MikkTSpace à l'import, convention glTF                             |
| Physique                 | Jolt Physics 5.6 (MIT), module `Physics`, simulée pendant le jeu   |
| Corps physiques          | Composants `RigidBody` + colliders, comme Unity ; composés par enfants |
| Formes de collision      | Boîte, sphère, capsule, cylindre, maillage (triangles ou convexe)  |
| Personnages              | `CharacterController` sur le personnage virtuel de Jolt            |
| Physique et jeu          | Requêtes, forces et contacts listés dans `SystemContext::physics`  |
| Couches de collision     | 16 couches nommées par projet, matrice de collisions               |
| Pas de simulation        | Pas fixe (60 Hz), poses interpolées pour l'affichage               |
| Préfabs                  | Scènes imbriquées liées à leur fichier, comme Godot                |
| Modifications d'instance | Champs, noms, composants et entités ajoutés ; le reste suit le préfab |
| Préfabs dans l'éditeur   | Onglet du préfab, instances mises à jour en direct, Revert, Make Local |
| Export d'un jeu          | Dossier prêt à distribuer : lecteur renommé, DLL, paquet d'assets  |
| Paquet d'un jeu          | Un fichier `.dvxpak` indexé, artefacts compressés zstd, mappé en mémoire |
| Source des assets        | `AssetSource` : base d'assets en développement, paquet une fois exporté |
| Réglages de lancement    | Fenêtre, plein écran, vsync, images, icône dans le `.dvxproj`      |
| Gameplay en C#           | Composants `Component` (Start/Update) et systèmes, .NET hébergé    |
| Composants C#            | Types décrits à l'exécution : la scène possède leurs données       |
| Compilation du C#        | SDK .NET (`dotnet build`) lancé par l'éditeur, rechargement à chaud |
| Fichiers de code         | Dossier `code/` dans FileSystem, aperçu, ouverture dans l'IDE      |
| Nouveau script           | *Add Component > New Script…*, en C# ou en C++                     |
| .NET des jeux exportés   | Runtime .NET embarqué dans `managed/`, rien à installer            |
| Références d'entités     | `EntityRef` : UUID en mémoire, suivi dans les préfabs, `resolve`   |
| Listes                   | `std::vector` de valeurs réfléchies, `list(...)` dans les fichiers |
| C++ vu du C#             | Vues `ref struct` générées de la réflexion, empreinte vérifiée     |
| Collisions en C#         | `OnCollisionEnter`, `OnTriggerEnter`... et `Physics.Contacts`      |
| Champs des composants C# | Chargés au début de chaque phase, écrits à sa fin                  |
| Rechargement du C#       | Champs non enregistrés conservés par nom, Start non rappelé        |
| Débogage du C#           | Attache depuis l'IDE, Play qui attend, symboles chargés            |
| Profileur                | Maison : zones CPU par thread, timestamps GPU par passe, panneau   |
| Mémoire des assets       | Estimée par l'`AssetManager`, par type et pour les plus lourds     |
| Audio                    | miniaudio + stb_vorbis, sons 2D ou spatialisés                    |
| Clips audio              | WAV, FLAC, MP3, Ogg Vorbis ; décodés au chargement ou à la lecture |
| Écouteur                 | `AudioListener`, sinon caméra principale                         |
| Mixage                   | Volume Master et 8 groupes nommés par projet                      |
| Animation                | Squelettes glTF, clips en sous-assets du modèle                   |
| Os                       | Une entité par os, pilotée par nom                                |
| Lecture                  | Composant `Animator` : un clip, fondu croisé, root motion en option |
| Machines à états         | Asset `.dvxanimator` (paramètres, états, transitions) joué par `Animator` |
| Événements d'animation   | Dans les réglages d'import des clips et le `.dvxframes`, `OnAnimationEvent` |
| Arbres de mélange        | 1D (seuils) et 2D (bandes de gradient), clips synchronisés        |
| Éditeur d'animator       | Panneau de graphe de nœuds, réglages dans l'inspecteur, annulation propre |
| Skinning                 | Dans le vertex shader, matrices d'os en buffer par frame          |
| Écrans de l'éditeur      | 2D, 3D et Script au centre de la barre de menus                    |
| Culling                  | Frustum et occlusion sur GPU, poses animées en compute, dessins par lots |
| Boîtes englobantes       | Cuites dans le maillage à l'import, transformées par instance      |
| Ombres locales           | Un atlas de 4096², tuiles réparties par importance                 |
| Transparence             | Tri par distance, passe après l'opaque, sans écrire la profondeur  |
| Prépasse                 | Profondeur, mouvement et normales avant l'ombrage                 |
| Anticrénelage            | Temporel : projection jitterée, historique borné par le voisinage  |
| Post-traitements         | Bloom, occlusion ambiante, table de couleurs, vignette, grain     |
| Réglages de l'image      | Sur le composant Camera, à côté de l'exposition                   |
| Interfaces               | Entités et composants : `Canvas`, `UiRect`, `UiImage`, `UiText`... |
| Placement                | Ancrages et marges, puis conteneurs ligne, colonne et grille       |
| Texte                    | Lettres dessinées à leur taille par FreeType, distances au-delà    |
| Entrées de l'interface   | Souris, clavier et manette, actions nommées lues par le jeu        |
| Saisie de texte          | `UiInput` : sélection, presse-papiers, mot de passe, multiligne    |
| Thèmes d'interface       | Asset `.dvxtheme` de styles nommés, référencé par le canevas       |
| Liaison de données       | `UiBinding` écrit un champ de composant dans un texte              |
| Journal                  | Fichier par lancement, le précédent gardé, lisible pendant le jeu  |
| Catégories du journal    | Dossier du moteur d'où vient le message, niveaux par `DEVEX_LOG`   |
| Plantages                | Pile symbolisée dans le journal, minidump à côté sous Windows      |
| Plantages du jeu en Play | Contenus par une garde : la partie s'arrête, l'éditeur prévient    |
| Manettes                 | SDL Gamepad, quatre manettes, sticks avec zone morte               |
| Éditeur de texte         | `UiTextArea` de `Devex::Ui`, couleurs par morceau                  |
| Autocomplétion           | LSP C#/C++ facultatif ; mots-clés et identifiants en secours      |

## Architecture cible

Chaque module est une bibliothèque d'objets CMake avec son API publique dans
`engine/include/devex/<module>/` et son implémentation dans `engine/src/<module>/`. Tous les
modules forment **une seule bibliothèque partagée**, `devex-engine` (`Devex::Engine`), que lient
les programmes, les tests et les modules de jeu : ils partagent ainsi un seul état du moteur
(registres, journal, renderer), et un jeu voit la même API C++ que l'éditeur. Elle n'exporte
que ce que ses en-têtes marquent **`DEVEX_API`** (`devex/core/Export.hpp`) : les classes et les
fonctions de `engine/include`, et celles des en-têtes internes que les tests éprouvent. Ses
parties sont compilées avec `DEVEX_BUILDING_ENGINE`, qui exporte ; tout le reste importe. Les
types du moteur déclarent leur réflexion par `DEVEX_DECLARE_ENGINE_REFLECTION`, exportée, et les
jeux par `DEVEX_DECLARE_REFLECTION` pour les leurs. Exporter tout (`WINDOWS_EXPORT_ALL_SYMBOLS`)
avait mené à 65 667 symboles, au-delà des 65 535 qu'une DLL Windows peut exporter, dont 17 800
instanciations de la bibliothèque standard et des dépendances que personne n'importait ; il en
reste un peu plus de 3 300. Une classe exportée génère toutes ses copies implicites : celles qui
ne se copient pas le disent (`= delete`). Les avertissements C4251 et C4275, sur les membres de la
bibliothèque standard des classes exportées, sont coupés : moteur et modules sont compilés par le
même compilateur, dans la même configuration, ce qu'un module de jeu doit respecter.
Les dépendances sont strictement descendantes : un module ne connaît jamais un module
situé au-dessus de lui, et le graphe reste sans cycle.

| Module          | Rôle                                                                      | Dépend de                     |
| --------------- | ------------------------------------------------------------------------- | ----------------------------- |
| `Core`          | types, `Result<T>`/`Error`, assert, log, handles, UUID, allocateurs, jobs | —                             |
| `Math`          | alias `Vec3`, `Mat4`, `Quat`…, conventions de repère et de profondeur     | Core, GLM                     |
| `Platform`      | fenêtre, entrées, temps, dialogues, bibliothèques partagées, processus    | Core, SDL3                    |
| `Reflection`    | description des champs (`TypeInfo`, `DEVEX_REFLECT`, `ValueKind`)         | Core, Math                    |
| `Serialization` | format texte `.dvx*` (sections, valeurs) ; plus tard archives cookées     | Core                          |
| `Asset`         | `AssetId`, données CPU (maillages, textures, matériaux, modèles, clips audio et d'animation, polices), `.dvxasset`, projet, paquet `.dvxpak` | Core, Math, Reflection, Serialization, zstd |
| `AssetImport`   | base d'assets, `.dvxmeta`, importeurs (textures, `.dvxmat`, `.dvxshader` et `.dvxshadergraph` par `slangc`, glTF, FBX, OBJ, sons, polices, courbes) | Asset, Scene, Audio, Platform, fastgltf, ufbx, basisu, stb, efsw |
| `Render`        | façade `Renderer` / `RenderWorld` ; tout `Vk*` reste dans `src/render/vulkan` | Core, Math, Platform, Asset, Vulkan |
| `Scene`         | entités, sparse sets, hiérarchie, composants intégrés, `.dvxscene`, sous-arbres, préfabs | Core, Math, Reflection, Serialization, Asset |
| `Audio`         | clips, mixage et groupes, sources et écouteur de la scène                | Core, Math, Asset, Scene, miniaudio, stb |
| `Animation`     | clips d'animation, échantillonnage, fondus, squelettes des `Animator`, tweens, images des sprites | Core, Math, Asset, Scene |
| `Particles`     | émetteurs et traînées de la scène, simulés sur les workers              | Core, Math, Asset, Scene             |
| `Physics`       | corps, colliders et personnages 3D de la scène, simulés par Jolt         | Core, Math, Asset, Scene, Jolt       |
| `Physics2D`     | corps, colliders, tuiles et personnages 2D de la scène, simulés par Box2D | Core, Math, Asset, Scene, Box2D     |
| `Navigation`    | cuisson des maillages de navigation, agents, obstacles et requêtes de chemin | Core, Math, Asset, Scene, Recast & Detour, zstd |
| `Ui`            | placement des canevas, mise en page du texte, survol et focus, dessin    | Core, Math, Asset, Scene, Render     |
| `Tools`         | panneaux en `Devex::Ui`, annulation, éditeur (viewport, gizmos, scènes, accueil) | Core, Platform, Render, Scene, Audio, Animation, Particles, Physics2D, Navigation, Ui, AssetImport, plutosvg |
| `Runtime`       | `Application`, boucle, mode éditeur et Play, modules de jeu, coroutines, `AssetManager`, extraction | tous les modules ci-dessus |

Au sommet : `devex-editor`, `devex-player` et les modules de jeu des projets.

Règles :

- aucun type `Vk*` ou `SDL_*` n'apparaît dans un header public hors de son module
  propriétaire, et les autres modules écrivent `devex::math::Vec3`, jamais `glm::vec3` ;
- `Scene` ne dépend pas de `Render` : `Runtime` extrait chaque frame les données de
  rendu depuis la scène vers le `RenderWorld` ;
- les importeurs vivent dans `AssetImport` et appartiennent aux outils (éditeur, cooker) ;
  `Runtime` s'en sert pendant le développement, un jeu exporté ne chargera que les `.dvxasset` ;
- `Render` ne dépend d'`Asset` que pour les données CPU (`MeshData`, `TextureData`), jamais de
  la base d'assets : `Runtime` résout les `AssetId` en handles du renderer ;
- un module nouveau arrive avec ses tests et une démonstration dans le bac à sable.
- aucune variable globale n'est partagée par un en-tête : chaque bibliothèque aurait sa copie.
  Ce qui doit être unique passe par une fonction du moteur, comme l'index des types de
  composants.

### Dépôt

```text
engine/        modules du moteur (include/ + src/)
managed/       Devex.Managed, l'API C# du moteur, compilée dans bin/managed
apps/editor/   devex-editor, l'éditeur
apps/player/   devex-player, qui lance un projet hors de l'éditeur
tools/         outils de build : devex-bindgen, qui génère les vues C# des composants C++
samples/       projets d'exemple : sandbox, le bac à sable des jalons, avec son code
shaders/       sources Slang du moteur, compilées dans bin/shaders
tests/         tests Catch2, un dossier par module, données dans tests/data
scripts/       outils de développement (assets d'exemple, liaisons C# générées)
third_party/   sources externes copiées (polices, icônes Lucide, ufbx), avec leur licence
cmake/         fonctions CMake partagées, outils de build (cmake/tools)
docs/          décisions et documentation
.github/       le workflow de l'intégration continue (GitHub Actions)
```

## Détails des décisions

### Partage du code et enregistrement des frames

Le nettoyage des petits helpers du 4 novembre 2026 est suivi du découpage des blocs plus longs :

- `render/vulkan/FrameGraph.cpp` conserve l'orchestration de `recordFrame`, la création des images
  et des étapes distinctes pour les ombres, la profondeur, l'éclairage, la scène, le picking,
  l'anticrénelage, les effets de lentille, le bloom, le tonemapping, les gizmos et les interfaces.
  Un contexte `FrameGraph` appartient à un seul appel et reste vivant jusqu'à `RenderGraph::execute`.
  Les callbacks peuvent référencer ce contexte et le renderer ; les valeurs locales d'une étape
  doivent être capturées par valeur. Le cache des ombres, les historiques temporels et les images
  des vues auxiliaires gardent leurs propriétaires et leur ordre d'exécution.
- `physics/PhysicsScene.hpp` partage entre Jolt et Box2D les signatures des corps, la recherche
  du corps parent et les transformations de scène. Les formes, contacts et solveurs restent propres
  à chaque backend. En 2D, la préparation de la pose préserve Z et les rotations hors du plan ;
  l'écriture du `Transform` relatif au parent et la propagation aux descendants sont communes.
- `tools/GraphEditor.hpp` et `.cpp` partagent la conversion des coordonnées, la grille réutilisant
  ses entités, la sauvegarde/réimportation et l'historique de 200 modifications des panneaux Animator
  et Shader Graph. Chacun conserve sa validation, ses nœuds, sa sélection et son interprétation.
- `core::trimmed` partage le retrait des espaces sans allocation ; le lecteur des symboles retire
  aussi les CR de fin de ligne, sans modifier le texte original.

### Rendu

- **Vulkan 1.3** (1.4 jusqu'au jalon 92, voir *Android*) : dynamic rendering, synchronization2 et
  descriptor indexing sans extension optionnelle. Aucun `VkRenderPass` legacy. Le moteur
  n'utilise rien de propre à la 1.4, sauf une limite : la prépasse passe 200 octets de push
  constants, que la 1.4 garantit (256) et la 1.3 non (128). Le device doit donc offrir 256 octets
  (`requiredPushConstantsSize`), comme tous les GPU de bureau ; une pipeline qui en demanderait
  plus échoue à sa création. Le BC est facultatif : un GPU qui ne le lit pas refuse les textures
  BC, une à une. Le chargeur Vulkan peut être plus ancien que le pilote (`requiredLoaderVersion`) :
  le moteur prend les commandes du device au pilote (`volkLoadDevice`), et un chargeur 1.1 ou plus
  récent accepte toute version demandée.
- **volk** charge Vulkan, **VMA** gère la mémoire GPU, des wrappers RAII minces maison
  encapsulent les objets Vulkan.
- Couche de validation Khronos active hors Release, **validation de synchronisation
  comprise** ; ses erreurs passent par le journal Devex et font échouer les tests `[gpu]`.
  Les avertissements généraux du loader (overlays tiers) sont rétrogradés en debug.
- **Découplage** : le gameplay remplit un instantané `RenderWorld` dans `onRender`, entre
  `Renderer::beginFrame` et `Renderer::endFrame`. Le renderer ne lit jamais l'état du jeu :
  un thread de rendu dédié pourra consommer ces instantanés sans changer l'API.
- **Présentation** : FIFO (VSync) par défaut ; Mailbox ou Immediate sur demande, avec
  repli sur FIFO si l'écran ne les propose pas.
- **GPU** : un GPU compatible (Vulkan 1.3, 256 octets de push constants, swapchain, dynamic rendering, synchronization2,
  buffer device address, shader draw parameters, une file qui dessine et présente) est choisi par ordre discret > intégré > virtuel >
  CPU, ou par nom via `preferredGpu`. Un seul `Renderer` existe à la fois (volk charge les
  fonctions du device globalement).
- **Frames** : 2 frames en vol, chacune avec son pool de commandes, sa fence et son
  sémaphore d'acquisition ; un sémaphore de présentation par image du swapchain.
- **Swapchain** : format sRGB (le renderer écrit des couleurs linéaires), recréé quand la
  taille en pixels change ou quand Vulkan le signale périmé ; aucune image n'est rendue
  tant que la fenêtre n'a pas de surface visible.
- **Redimensionnement en direct** : pendant la boucle modale de Windows, SDL envoie des
  `SDL_EVENT_WINDOW_EXPOSED` (live resize) sur le thread principal ; `Platform` les
  transmet à un callback et `Runtime` y exécute une frame complète.
- **Render graph** (`src/render/vulkan/RenderGraph`) : une frame est une suite de passes
  qui déclarent comment elles utilisent chaque image (attachement couleur ou profondeur,
  lecture en fragment ou en compute, écriture storage, présentation). Avant chaque passe, le
  graphe émet les barrières synchronization2 depuis l'usage précédent de l'image, et nomme la
  passe pour les débogueurs quand la validation est active. Les images transitoires viennent
  d'un **pool propre à chaque contexte de frame**, gardées d'une frame à l'autre tant qu'elles
  servent : deux frames en vol ne partagent jamais une image. Pas encore d'élimination de
  passes ni de partage de mémoire entre images.
- **Frame** : ombres locales (si des lumières en projettent), prépasse (profondeur, mouvement et
  normales), occlusion ambiante (si demandée),
  ombres du soleil (4 couches d'une image `D32` 2048²), scène HDR `RGBA16F` avec les maillages
  puis le ciel, puis les surfaces transparentes triées, mesure de luminance (si exposition
  automatique), sélection (si demandée), masque des objets entourés (s'il y en a), anticrénelage
  temporel (si demandé), objectif (profondeur de champ et flou de mouvement, si demandés), chaîne
  du bloom (si demandé), tonemapping et étalonnage vers la cible,
  overlay des outils, interface du jeu, puis la couche des outils sur le swapchain.
- **Vues** : `RenderWorld::views` (au plus quatre) dessine la scène par d'autres caméras, chacune dans
  une image à elle que les outils montrent par un lot qui lit `UiSource::View` et l'identifiant de la
  vue : le jeu que l'éditeur joue à côté de la scène. Une vue est enregistrée avant l'image principale,
  dans sa propre soumission, avec les mêmes passes : ses contextes de frame à elle (commandes, buffers
  de la caméra, lumières et clusters, particules triées, sprites vus, luminance), un banc à elle des
  descriptor sets de frame, que les passes lisent et qu'on ne peut pas réécrire pendant qu'une frame
  les utilise, et ce qu'elle garde d'une frame à l'autre (historique de l'anticrénelage, matrice
  précédente, exposition), échangé avec celui du renderer le temps de l'enregistrer. Les maillages,
  textures, matériaux, pipelines et le ciel sont partagés. Son image, en double comme l'historique,
  une par contexte de frame, est lue par la frame principale du même contexte, qui l'importe dans son
  graphe : la barrière suit l'ordre des soumissions sur la file. Une vue ne dessine ni lignes, ni
  contours, ni sélection ; l'interface du jeu va sur celle qui la demande (`RenderView::interface`),
  et plus sur l'image principale. Les mouvements et les poses précédentes restent ceux de la frame :
  seule l'image principale les retient. `Renderer::requestViewCapture` en fait une capture. Une
  cinquième vue prend la place de celle dessinée il y a le plus longtemps. Les copies vers le GPU de
  la frame sont enregistrées par l'image principale, après les vues : une vue laisse de côté, sur une
  copie des listes, ce qui attend la sienne, et un maillage tout juste créé y paraît une frame après
  l'image principale. lavapipe l'a trouvé sur la CI : il dessine sur le processeur, et lisait hors de
  buffers pas encore remplis, là où un vrai GPU lisait n'importe quoi sans planter.
- **Cible** : sans `RenderWorld::viewport`, la scène est dessinée sur tout le swapchain.
  Avec, elle l'est dans une image de cette taille (format du swapchain, au plus 8192²) que les
  outils affichent dans un panneau, par un lot de leur couche qui lit `UiSource::SceneImage`.
- **Surfaces d'interface** : `RenderWorld::uiSurfaces` porte des interfaces dessinées chacune dans
  une image à elle plutôt que sur la scène (`UiSurface` : identifiant, taille en pixels, couleur de
  fond, sommets, indices et lots, comme l'interface du jeu). Ce sont les panneaux de l'éditeur faits
  avec `Devex::Ui`. Chaque surface est une image transitoire du graphe (passe « Interface
  surface », au format de la cible avec une vue au format des outils), que les outils montrent par
  un lot qui lit `UiSource::Surface` et l'identifiant de la surface. Un lot dont l'image n'a pas été
  dessinée dans la frame est sauté plutôt que de lire une texture qui n'existe pas. Les surfaces
  ne sont dessinées qu'avec la couche des outils. Elles sont écrites par la vue UNORM de leur image,
  le shader encodant les couleurs pour l'écran avant le mélange (`displaySpace`) : le mélange se
  fait alors en espace d'affichage, et des lettres claires sur un panneau sombre gardent leur
  finesse (mélangées en lumière, elles paraissaient plus grasses). L'interface des jeux, elle,
  reste mélangée en lumière.
- **Couche des outils** : `RenderWorld::toolsVertices`, `toolsIndices` et `toolsDraws`, une
  interface comme celle du jeu, en pixels de la fenêtre, dessinée en dernier sur le swapchain
  (passe « Tools ») avec le pipeline de l'interface : les fonds que pose l'éditeur, et ses images.
  L'image de la scène et celles des surfaces occupent les derniers emplacements du tableau de
  textures, un bloc de 32 par contexte de frame (la scène, puis les surfaces dans l'ordre de la
  frame) réécrit à chaque frame, quand la frame précédente de ce contexte, la dernière à les lire,
  est terminée : le shader ne change pas. Ces images tiennent déjà les couleurs de l'écran, qu'un
  lot montre telles quelles, sans les encoder une seconde fois.
- **Sélection à la souris** (*picking*) : `RenderWorld::pick` demande les objets visibles dans un
  rectangle de l'image, un pixel pour un clic. Une passe dessine tous les maillages dans une cible
  `R32_UINT` de la taille du rectangle (réduite à 512 pixels de côté au plus) avec une projection
  qui étire ce rectangle sur toute la cible, en écrivant `MeshInstance::objectId` (0 = rien) et en
  respectant le mode alpha `mask` ; les valeurs sont copiées dans un buffer visible par le CPU et
  lues quand la frame est terminée, en général deux frames plus tard
  (`Renderer::takePickResults`) : l'objet au milieu du rectangle, et chaque objet vu, une fois.
  Un grand rectangle regardé en moins de pixels qu'il n'en couvre peut manquer un objet de
  quelques pixels. `Runtime` identifie chaque instance par l'index de son entité plus un.
- **Overlay des outils** : lignes et triangles colorés (`RenderWorld::sceneLines`,
  `overlayLines`, `overlayTriangles`) dessinés en mélange alpha après le tonemapping. Les
  lignes de scène sont cachées par les surfaces plus proches : elles testent la profondeur de la
  scène. La grille coplanaire adapte sa profondeur au jitter du rendu et reçoit un léger biais ;
  les autres traits gardent leur profondeur réelle. Les overlays passent devant tout. Les instances
  `outlined` sont dessinées dans un masque `R8`, puis un plein écran trace le contour orange des
  pixels hors masque à moins de deux pixels de lui. Chaque trait est élargi en triangles avec une
  couverture lissée : largeur réglable en pixels, 1,5 par défaut, sans dépendre de `wideLines`.
- **Profondeur** : reverse-Z à far plane infini (`math::perspectiveReverseZ`), `D32_SFLOAT`
  effacée à 0 et test `GREATER_OR_EQUAL`. La projection de `Math` garde Y vers le haut ; le
  renderer applique la correction du clip space Vulkan (Y vers le bas).
- **Slang** : `cmake/DevexShaders.cmake` compile chaque shader d'entrée (`prepass`, `mesh`,
  `shadow`, `sky`, `ao`, `taa`, `bloom`, `tonemap`, `luminance`, `ibl`, `pick`, `overlay`, `ui`)
  en un `.spv` contenant tous ses points d'entrée
  (`-fvk-use-entrypoint-name`), avec des matrices column-major comme GLM ; les modules
  importés (`common`, `pbr`) entrent dans le depfile. Une erreur de shader est une erreur de
  build. L'API Slang servira plus tard au rechargement à chaud dans l'éditeur. En Vulkan,
  `SV_VertexID` ne compte pas le premier sommet du dessin : un dessin qui commence au milieu
  d'un buffer reçoit l'adresse de ce premier sommet.
- **Données GPU** : vertex pulling. Les shaders lisent sommets et données de scène via des
  *buffer device addresses* passées en push constants (128 octets pour un dessin, 200 pour la
  prépasse qui ajoute la place précédente de l'instance ; 256 sont exigés du device) ; pas de
  vertex input state. Sommets de 48 octets : position, normale, UV et
  tangente. Les dispositions mémoire C++ et Slang sont
  vérifiées par `static_assert` (`src/render/vulkan/GpuData.hpp`). Le descriptor set
  global bindless porte les textures (voir ci-dessous).
- **Maillages** : `Renderer::createMesh` valide les données, crée les buffers et remplit un buffer
  de staging VMA, puis renvoie aussitôt un `MeshHandle` générationnel (`core::SlotMap`) ; la
  copie vers le GPU vient avec les frames suivantes (voir *Envois au GPU*). `destroyMesh` retarde la libération jusqu'à ce qu'aucune frame en
  vol ne puisse encore l'utiliser. Faces avant dans le sens antihoraire, back-face culling.
  Un maillage a des **sous-maillages** (plages d'indices) ; le `RenderWorld` contient une
  instance par sous-maillage avec son matériau.
- **Envois au GPU** : ni `createMesh` ni `createTexture` n'attendent plus le GPU. Chaque création
  laisse une copie en attente ; au début d'une frame, après l'attente de sa fence, le renderer
  prend les copies qui tiennent dans son budget (`RendererConfig::uploadBytesPerFrame`, 64 Mo ;
  la première passe toujours, pour qu'une grosse texture n'attende pas indéfiniment) et les
  enregistre dans une passe *Uploads* en tête du render graph, suivie d'une barrière vers toutes
  les lectures ; les buffers de staging sont libérés quand la frame est finie. Jusqu'à sa copie,
  un maillage n'est pas dessiné (ses instances sont retirées de la frame), une texture est
  échantillonnée comme la texture par défaut (blanche ou normale plate) et les éléments
  d'interface qui la dessinent sont laissés de côté ; un ciel attend d'être copié pour être cuit
  en IBL. `Renderer::isReady` dit si c'est fait ; les statistiques donnent les copies en attente
  et ce que la dernière frame a copié. Une copie créée pendant une frame est enregistrée dans la
  même, avant ses passes : ce qui tient dans le budget s'affiche aussitôt. Les textures propres
  au renderer (blanche, normale plate) et la cuisson de l'IBL restent synchrones. Une file de
  transfert dédiée viendra plus tard.
- **Textures** : `Renderer::createTexture` prend tous les niveaux de mip d'un `TextureData`
  (RGBA8, BC5, BC7, RGBA16F) et renvoie un `TextureHandle`. Elles vivent dans **un descriptor
  set global bindless** (set 0 : tableau de `Texture2D` indexé, `PARTIALLY_BOUND` et
  `UPDATE_AFTER_BIND`, 8192 emplacements au plus, sampler linéaire, répétition, anisotrope
  x16), qui porte aussi l'IBL, la table BRDF et le ciel. Le set 1, un par contexte de frame,
  porte ce que la frame produit : carte d'ombres, couleur de scène, masque de sélection,
  mouvement et normales de la prépasse, occlusion ambiante, historique de l'anticrénelage,
  profondeur, image résolue et les cinq niveaux de la chaîne du bloom. Les
  emplacements 0 et 1 sont une texture blanche et une normale plate qui remplacent les textures
  absentes. Une texture détruite garde son emplacement jusqu'à la fin des frames en vol, puis
  l'emplacement repointe vers le blanc avant d'être réutilisé.
- **Matériaux** : `createMaterial` / `updateMaterial` / `destroyMaterial` sur un `MaterialDesc`
  (paramètres glTF avec des `TextureHandle`). Le renderer en tire une table `GpuMaterial` de 80
  octets dont **chaque frame en vol garde sa copie** (buffer adressé par `SceneData`), recopiée
  quand un matériau ou une texture change. Le shader utilise tous les paramètres : couleur de
  base, métal et rugosité (rugosité bornée à 0,045), normal map (BC5, Z reconstruit, échelle),
  occlusion (sur la lumière indirecte, multipliée par celle mesurée à l'écran), émission et mode
  alpha `mask` (discard, ombres comprises) ou `blend` (dessiné dans la passe transparente, trié,
  sans ombre). Les matériaux `doubleSided` utilisent un second pipeline sans culling et éclairent
  la face arrière avec la normale retournée. Un matériau par défaut gris clair sert aux instances
  sans matériau.
- **Normales** : transformées par la matrice des cofacteurs (signe du déterminant compris), juste
  sous échelle non uniforme ; la tangente suit la matrice du modèle et son signe s'inverse
  sous un miroir.
- **Éclairage** : BRDF GGX, visibilité de Smith corrélée en hauteur, Fresnel de Schlick,
  diffus lambertien ; pas encore de compensation multi-diffusion.
  - *Soleil* : illuminance en lux (couleur × température × intensité), ombré par cascades.
  - *Lumières locales* : intensité en candelas (lumens / 4π, y compris pour les spots),
    atténuation en carré inverse avec une fenêtre qui s'annule à la portée, cônes des spots
    lissés entre les angles intérieur et extérieur.
  - *Clusters* : grille de 16 × 9 tuiles et 24 tranches logarithmiques entre le plan proche et
    500 m ; chaque frame, le CPU teste la sphère d'influence de chaque lumière contre les boîtes
    des clusters (`src/render/Lighting`) et envoie la liste par frame.
  - *Environnement* : un ciel équirectangulaire HDR (ou blanc uniforme) est converti en
    cubemap 512², préfiltré pour 6 rugosités (GGX, échantillonnage d'importance filtré) et
    intégré en irradiance 32², par des compute shaders exécutés quand la texture du ciel
    change ; la table BRDF split-sum (128²) est calculée au démarrage. `color`, `intensity`
    (nits) et `rotation` s'appliquent sans nouveau calcul. Le ciel est dessiné derrière la
    scène depuis la texture elle-même. Dans la boîte d'une sonde de réflexion, la sonde prend sa
    place dans les reflets (voir *Sondes de réflexion*).
- **Ombres** : 4 cascades réparties entre découpage logarithmique et uniforme (λ = 0,75) jusqu'à
  `shadowDistance`, chacune ajustée sur la sphère englobante de sa tranche et alignée sur les
  texels pour ne pas scintiller ; biais de pente dynamique, décalage le long de la normale d'un
  texel et demi, filtrage 3 × 3 par comparaisons bilinéaires, fondu sur le dernier dixième de
  la distance. Depth clamp quand le GPU le permet.
- **Exposition** : EV100 → échelle `1 / (1,2 × 2^EV100)`. Toute la lumière est **pré-exposée**
  dans le shader, ce qui garde les valeurs dans la plage des demi-flottants. L'émission des
  matériaux est relative à l'exposition : une couleur émissive de 1 s'affiche claire quelle que
  soit la lumière. En automatique, un compute shader relève la luminance sur une grille de
  64 × 36 ; le CPU la relit quand la frame est terminée, en fait la moyenne géométrique entre les
  10e et 90e centiles, vise le gris moyen à 18 %, borne entre `minEv100` et `maxEv100` et
  s'adapte exponentiellement (`adaptationSpeed`).
- **Tonemapping** : AgX (sigmoïde du look par défaut de Blender), Khronos PBR Neutral, ACES
  (approximation de Narkowicz) ou aucun, choisi sur la caméra ; sortie linéaire, encodée sRGB
  par le swapchain. La même passe ajoute le bloom et applique l'étalonnage (voir *Transparence
  et post-traitements*).
- **Limites actuelles** : occlusion limitée aux instances standard opaques ou découpées,
  lumière
  indirecte cuite seulement (sondes et volumes ne suivent pas la scène pendant le jeu),
  transparence triée par instance (deux surfaces qui s'entrecroisent restent
  fausses), et traînées possibles derrière un objet très rapide, que l'anticrénelage temporel ne
  rattrape pas toujours.
- **GPU requis en plus** : descriptor indexing (tableaux runtime, partially bound, update after
  bind, indexation non uniforme), compression BC, et une file graphique qui fait aussi du
  compute. `drawIndirectFirstInstance` est pris quand il est là : sans lui, le CPU culle et
  dessine chaque instance, comme avant le jalon 85.
- Une RHI ne sera extraite que lorsqu'un second backend (DX12, Metal) aura un besoin
  réel.

### Monde et scènes

- L'utilisateur manipule des `Entity` avec des composants (`Transform`, `Camera`,
  `MeshRenderer`…) organisés en hiérarchie.
- **Entités** : en mémoire, un handle générationnel (`scene::Entity`) qui devient invalide
  à la destruction ; chaque entité a aussi un **UUID** stable et un nom. Les fichiers et
  les références durables utilisent l'UUID (`Scene::findEntity`).
- **Stockage** : sparse sets maison. Un `ComponentPool<T>` par type garde les composants
  contigus ; retirer un composant déplace le dernier à sa place. `scene.view<A, B>()`
  parcourt le plus petit des pools concernés. Ajouter ou retirer des composants de ces
  types pendant l'itération invalide la vue.
- **Types de composants** : un index attribué au premier usage, par le moteur, à partir du nom
  décoré du type (`typeid(T).raw_name()`, qui distingue les espaces de noms anonymes) : l'éditeur
  et les modules de jeu s'accordent sur les index, qui ne sont pas stables d'une exécution à
  l'autre. Chaque pool retient la bibliothèque dont le code le gère (`moduleAnchor`), pour être
  détruit avant qu'elle ne soit déchargée.
- **Copie** : `Scene::clone` copie entités, noms, hiérarchie et composants **avec les mêmes
  handles** : un handle obtenu dans la scène éditée désigne la même entité dans la copie jouée.
  Les composants doivent être copiables. `Scene::entityAtIndex` retrouve l'entité vivante d'un
  index, comme ceux que renvoie la sélection sur le GPU.
- **Hiérarchie** : parent, premier et dernier enfant, frères précédent et suivant ; l'ordre
  des enfants et des racines est conservé. `setParent` refuse les cycles et garde la
  transformation locale. Détruire une entité détruit ses descendants.
- **Modèles** : `scene::instantiateModel` crée une entité racine puis une entité par nœud du
  modèle (`Transform`, et `MeshRenderer` si le nœud a un maillage). Ce sont des copies : maillages
  et matériaux restent liés par `AssetId` et suivent les réimports, pas la hiérarchie.
- **Préfabs** : voir la section *Préfabs*.
- **Transformations** : `Transform` (position, rotation, échelle locales) ;
  `Scene::updateTransforms` calcule `WorldTransform` parents d'abord, chaque frame, après
  `onUpdate`. Une entité sans `Transform` transmet celle de son parent.
- **Composants intégrés** : `Transform`, `WorldTransform` (calculé, jamais sauvegardé),
  `MeshRenderer` (maillage et matériau qui remplace ceux des sous-maillages s'il est valide),
  `Camera` (la première `primary` est utilisée ; exposition et tonemapping), `DirectionalLight`
  (couleur, température, illuminance en lux, ombres), `PointLight` et `SpotLight` (couleur,
  température, puissance en lumens, portée, angles des cônes), `Environment` (ciel HDR,
  couleur, luminance en nits, rotation ; le premier est utilisé).
- **Réflexion** : chaque composant déclare ses champs avec `DEVEX_DECLARE_REFLECTION` (header)
  et `DEVEX_REFLECT` (source). Types de valeurs : bool, int32, uint32, float, string, vec2,
  vec3, vec4, quat, UUID, `AssetId`, énumérations (`EnumNames<T>` liste les noms, écrits
  en texte dans les fichiers) et références d'entités ; et des listes de toutes ces valeurs sauf
  bool (`std::vector<T>`, décrit par `ListOps` : taille, élément, insertion, suppression). Des
  indications guident l'inspecteur (`FieldHints`) : type d'asset attendu, couleur, angle affiché
  en degrés ; `hidden` cache un champ de l'inspecteur, `runtime` marque l'état que le moteur tient
  pendant le jeu (ni sauvegardé, ni copié, ni montré). La réflexion connaît aussi la taille des types et l'emplacement de chaque champ,
  que les vues C# utilisent. MSVC 19.51 ne fournit pas encore `<meta>` (réflexion C++26) ; ces
  déclarations pourront alors être générées.
- **Références d'entités** : un champ `scene::EntityRef` désigne une autre entité de la même scène
  par son **UUID**, pas par son handle, si bien qu'il survit à l'enregistrement, à la copie jouée, à
  l'annulation et aux préfabs : en chargeant une instance, les références entre les entités du
  préfab sont remplacées par les UUID dérivés de l'instance (sur le texte, avant les
  modifications), celles qui sortent du préfab restent telles quelles et ne désignent rien.
  `Scene::resolve` donne l'entité (invalide quand la référence est vide ou l'entité détruite),
  `Scene::reference` la référence. Fichiers : `entity("<uuid>")`, ou `entity()`. L'inspecteur les
  choisit dans un menu de la scène ou par glisser-déposer depuis l'arbre.
- **Listes** : écrites `list(a, b, c)` ; une valeur invalide laisse la liste inchangée.
  L'inspecteur montre leur taille, un bouton pour ajouter un élément et un pour retirer chacun ;
  chaque changement est une étape d'annulation de toute la liste, et une instance de préfab
  remplace la liste entière quand elle la modifie.
- **Composants du jeu** : une struct, sa réflexion, puis `scene::registerComponent<T>()` (ou
  `GameRegistry::component<T>()` dans un module de jeu). La déclaration de réflexion doit être dans
  l'espace de noms du type, où la recherche dépendante des arguments la trouve.
- **Composants conservés** : un composant d'un type non enregistré, comme celui d'un module de
  jeu absent ou en cours de rechargement, est gardé tel qu'il a été lu (`PreservedComponents`,
  ses sections de fichier) : il est réécrit à l'enregistrement, copié avec la scène, affiché grisé
  par l'inspecteur, et recréé par `restorePreservedComponents` dès que son type est enregistré.
  `preserveComponentPool` fait l'inverse pour un pool entier.
- **Rendu de la scène** : `Runtime` extrait chaque frame la caméra, la première lumière
  directionnelle, toutes les lumières locales, le premier environnement et une instance par
  sous-maillage de chaque `MeshRenderer` dont le maillage est disponible dans l'`AssetManager`,
  convertit les unités (`render/Photometry.hpp`), puis appelle `onRender` pour les ajouts
  éventuels.
- Repère : **Y-up, main droite**, +X droite, -Z avant, mètres, angles en radians.
  glTF s'importe sans conversion ; FBX et OBJ sont convertis à l'import (voir *Assets*).

### Formats de fichiers

Projet utilisateur :

```text
MyGame/
  MyGame.dvxproj              # [project format=1 name="MyGame" startup_scene="res://…"]
  code/                       # module de jeu, facultatif
    CMakeLists.txt            # find_package(Devex) puis devex_add_game_module
    Game.cpp
  assets/
    scenes/Main.dvxscene
    scenes/Main.dvxscene.dvxmeta
    prefabs/hero.dvxprefab    # à venir
    materials/rock.dvxmat
    materials/rock.dvxmat.dvxmeta
    ui/game.dvxtheme          # styles des interfaces, référencé par les canevas
    curves/hover.dvxcurve     # courbe dessinée qui adoucit les tweens
    scenes/intro.dvxanims     # animations des champs, jouées par un AnimationPlayer
    models/hero.glb
    models/hero.glb.dvxmeta   # UUID, options d'import et sous-assets
  .devex/                     # cache d'import local, ignoré par Git
    imported/<uuid>.dvxasset  # données cuites, une par asset
    sources/<uuid>.dvxsource  # dernier import de chaque fichier source
    editor.dvx                # dernière scène ouverte et caméra de l'éditeur
    code/<configuration>/     # build du module de jeu (bin/Game.dll)
    code/modules/             # copies chargées du module
```

Format texte commun à tous les `.dvx*` (`Devex::Serialization`) : des sections
`[type clé=valeur …]` suivies de lignes `clé = valeur`, commentaires `#`. Les valeurs sont
des booléens, entiers, réels (écrits sous leur forme la plus courte qui relit la même
valeur), chaînes avec échappements, ou appels comme `vec3(0, 1, 0)`. Une en-tête et une
propriété tiennent chacune sur une ligne ; les erreurs donnent ligne et colonne. Les appels
imbriqués sont limités à 64 niveaux pour borner la pile et la profondeur des valeurs conservées.
Les champs `float` refusent les nombres non finis ou hors de leur plage avant conversion, y compris
dans les vecteurs et quaternions ; les extrêmes finis s'écrivent avec assez de chiffres pour se
relire. Les attributs des sommets, les boîtes, les poids et la pose de liaison des maillages doivent
être finis.

Scène (`.dvxscene`, format 1) :

```text
[scene format=1 kind="3d"]

[entity uuid="6f1c2a9e-3b7d-4e21-9a55-0c8d7e4f1b23" name="Player"]
parent = "b41e7c02-9d3a-4f6e-8c11-5a2e9b7d0f44"

[component type="Transform"]
position = vec3(0, 1, 0)
rotation = quat(0, 0, 0, 1)
scale = vec3(1, 1, 1)

[component type="MeshRenderer"]
mesh = asset("00000000-0000-0000-0000-000000000001")
```

- `kind` dit pour quel écran de l'éditeur la scène est faite, `"2d"` ou `"3d"` (voir *Sprites et
  jeux 2D*) ; absent, la scène est classée à la lecture. Le format reste 1.
- Les sections `component` appartiennent à l'entité qui les précède. Les parents sont
  écrits avant leurs enfants, dans l'ordre de la hiérarchie ; les quaternions en `x, y, z, w`.
- Un type de composant ou un champ inconnu est ignoré avec un avertissement (un moteur
  plus ancien ouvre une scène plus récente) ; une valeur invalide est une erreur.
- Les références entre fichiers passent par **UUID**, jamais par chemin : renommer ou
  déplacer un asset ne casse rien. Les primitives intégrées ont des UUID réservés :
  `…0001` cube, `…0002` sphère, `…0003` plan.
- Les chemins affichés utilisent le schéma `res://`, relatif au dossier du `.dvxproj`
  (`res://assets/models/hero.glb`).
- L'export d'un jeu empaquettera les `.dvxasset` du cache : ce sont déjà les données **binaires
  cuites** chargées sans parsing.
- Une scène est un **asset** : son `.dvxmeta` lui donne un `AssetId`, son import vérifie qu'elle
  se charge (sans charger ses préfabs, importés à part) et range son texte dans un artefact
  `scene`, pour qu'un jeu charge un niveau par identifiant.
- Une **instance de préfab** est une section `entity` avec `prefab = asset("…")`, suivie de ses
  sections `override` (voir *Préfabs*). Le format reste 1 : un moteur plus ancien ignore
  `override` avec un avertissement et charge l'instance vide.

Import (`.dvxmeta`, format 1), écrit par la base d'assets et versionné :

```text
[asset format=1 uuid="fa17e48e-77a9-48d6-9cb6-3075791e73bf" importer="gltf"]
compress_textures = true
texture_quality = "normal"

[subasset type="material" key="Wood" uuid="7eb218af-8a08-4b1b-9029-bd3c909fd943"]
[subasset type="mesh" key="Crate" uuid="0a4571b3-aa2e-4421-a385-09466c6dee9c"]
```

Matériau (`.dvxmat`, format 2, ou 3 quand il a des détails de surface ; le format 1 se lit toujours), toutes les
propriétés sont facultatives :

```text
[material format=2]
base_color = vec4(1, 1, 1, 1)
base_color_texture = asset("0d958a7c-6376-440a-bd9b-4276675c6896")
metallic = 0
roughness = 0.9
emissive = vec3(0, 0, 0)
alpha_mode = "opaque"        # "mask" utilise alpha_cutoff, "blend"
double_sided = false
```

Les autres propriétés sont `metallic_roughness_texture`, `normal_texture`, `normal_scale`,
`occlusion_texture`, `occlusion_strength`, `emissive_texture` et `alpha_cutoff`. Sans texture,
métal 0 et rugosité 1 par défaut (un import glTF écrit ses propres valeurs).

Les détails d'une surface (vernis, anisotropie, triplanaire, réfraction...) s'écrivent à la suite, dans un fichier au
format 3, et seulement ceux qui changent quelque chose :

```text
[material format=3]
base_color = vec4(0.95, 0.99, 1, 0.05)
roughness = 0.02
alpha_mode = "blend"
refraction = 0.35
```

Un matériau dessiné par un shader du projet le nomme, et donne ses uniforms dans une section à
part : nombres, `vec2(...)` à `vec4(...)`, `true` ou `false`, `asset("...")` pour les textures.

```text
[material format=2]
shader = asset("a7a3a41f-7f3c-53b2-a3f9-05d8f9fcaac7")

[parameters]
wave_height = 0.08
shallow_color = vec3(0.03, 0.3, 0.38)
```

Shader (`.dvxshader`), en Slang, son type d'abord :

```text
shader_type spatial;
render_mode cull_disabled;

uniform float3 tint : source_color = float3(0.2, 0.5, 0.9);
uniform float speed : hint_range(0.0, 4.0) = 1.0;
uniform sampler2D noise : hint_default_white;

void vertex() { VERTEX.y += sin(TIME * speed + VERTEX.x) * 0.1; }
void fragment() { ALBEDO = tint * texture(noise, UV).rgb; }
```

Un `instance uniform` prend une valeur par objet. Le renderer de l'objet la garde dans deux listes
cachées de son composant, écrites seulement quand elles ne sont pas vides :

```text
[component type="MeshRenderer"]
mesh = asset("00000000-0000-0000-0000-000000000001")
material = asset("56258943-f32a-5b75-b0b6-b7ecc1eda5ee")
instance_shader_parameters = list("glow")
instance_shader_values = list(vec4(0.3, 1, 0.45, 1))
```

Les événements d'une animation sont une liste d'`event(instant, "nom")`. Ceux d'un clip d'un
modèle vont dans la section de son sous-asset du `.dvxmeta`, en secondes ; ceux d'une animation de
sprite dans sa section du `.dvxframes`, sur ses images :

```text
[subasset type="animation" key="Walk" uuid="905859b5-6eb4-4bd7-9280-c73e4dee07f2"]
events = list(event(0.25, "step"), event(0.75, "step"))

[animation name="run" fps=12 loop=true]
frames = list(asset("15aecb0a-409c-5861-8269-c5c6d77c1769"), ...)
events = list(event(1, "step"), event(4, "step"))
```

Graphe de shader (`.dvxshadergraph`, format 1) : son type et ses modes de rendu, puis ses nœuds,
chacun avec sa fonction, sa position, ses réglages et les valeurs de ses entrées sans lien, puis
ses liens, d'une sortie (`from_port`) vers une entrée (`to_port`) :

```text
[shader_graph format=1 type="spatial"]
render_modes = list("unshaded", "blend_add")

[node id=2 type="output" function="fragment"]
position = vec2(900, 40)
values = list(vec4(0, 0, 0, 0), vec4(1, 0, 0, 0))

[node id=4 type="parameter" function="fragment"]
position = vec2(360, -160)
type = "color"
name = "glow"
value = vec4(0.25, 0.7, 1, 1)

[link from=4 from_port=0 to=2 to_port=0]
```

Courbe (`.dvxcurve`, format 1), deux clés au moins, dans l'ordre du temps ; le temps va de 0 au
début du tween à 1 à sa fin, la valeur de 0 à la valeur de départ à 1 à la valeur d'arrivée, et
les pentes (`in`, `out`, en valeur par unité de temps, 0 par défaut) règlent la spline d'Hermite
entre deux clés :

```text
[curve format=1]
[key time=0 value=0 in=0 out=0]
[key time=0.6 value=1.08 in=0.9 out=0.9]
[key time=1 value=1 in=0 out=0]
```

Animations (`.dvxanims`, format 1) : chaque animation, sa durée en secondes, sa boucle (`none`, `loop` ou `ping_pong`) et le
pas de l'éditeur, puis ses pistes. Une piste nomme l'entité par son chemin depuis la racine du lecteur (`Frame/Door`, rien pour
la racine, `..` pour un parent, `Coin#2` pour le deuxième enfant de ce nom) et le champ. Ses clés disent leur instant, leur
valeur et, si elle n'est pas linéaire, la façon d'aller à la suivante. Les pistes `event`, `audio` et `clip` ont un nom, un son
avec son volume, un clip avec son fondu ou l'animation d'un autre lecteur :

```text
[animations format=1]

[animation name="open" length=1.5 loop="none" step=0.1]

[track target="Frame/Door" field="Transform.rotation"]
keys = list(key(0, quat(0, 0, 0, 1), "out_cubic"), key(1.2, quat(0, 0.79, 0, 0.61)))

[track kind="audio" target="Frame/Door"]
keys = list(key(0, asset("c47b2e90-1f6a-4d3e-8b95-3a0c7e2d9f14"), 0.8))

[track kind="event"]
keys = list(key(1.2, "opened"))
```

Artefact (`.dvxasset`) : en-tête `DVXA`, type d'asset, version de disposition du type, puis les
données en little-endian (`serialization::BinaryWriter`). Changer la disposition d'un type
augmente sa version ; changer ce que produit un importeur augmente la version de l'importeur.
Dans les deux cas, les sources concernées sont réimportées.

Paquet d'un jeu exporté (`.dvxpak`, format 1) : en-tête `DVXPAK` avec la position de l'index, les
artefacts les uns après les autres, puis l'index. L'index donne le texte du `.dvxproj` du jeu,
son icône, puis un enregistrement par asset : identifiant, type, nom, chemin `res://` du fichier
source pour les assets principaux, asset source, et où sont ses octets. Un artefact est compressé
avec zstd quand cela lui fait gagner au moins un dixième. L'index est écrit en dernier, pour que
les assets s'écrivent au fil de leur lecture.

### Export d'un jeu

- **Résultat** : un dossier qui tourne sans l'éditeur, sans le projet et sans les sources :
  `<Jeu>.exe` (le lecteur `devex-player` renommé, son icône remplacée, et basculé en application
  fenêtrée pour qu'aucune console ne s'ouvre derrière le jeu), `<Jeu>.dvxpak`,
  `Game.dll`, `devex-engine.dll` et les autres bibliothèques du build du moteur, les shaders, le
  runtime C++ quand le build du moteur le fournit (`bin/redist`, copié par CMake en Release), et
  `devex-export.txt` qui marque le dossier comme un export. Un export Debug emporte aussi
  `resources/` pour la surcouche d'outils (F1).
- **Sous Linux** : `<Jeu>` (le lecteur renommé), `<Jeu>.dvxpak`, `libGame.so`,
  `libdevex-engine.so`, les shaders, `managed/` avec le runtime .NET de Linux, et `<Jeu>.desktop` et
  `<Jeu>.png` pour l'installer dans un bureau (voir *Bureaux Linux*). Le lecteur cherche ses
  bibliothèques dans son propre dossier puis dans `lib/` à côté de `bin/` (`RUNPATH
  $ORIGIN:$ORIGIN/../lib`), ce qui sert le jeu exporté comme le build et le moteur installé ; le
  module du jeu, chargé après le moteur, ne cherche qu'à côté de lui (`$ORIGIN`), plutôt que dans le
  moteur de la machine qui l'a compilé. Le dossier de sortie par défaut est `export/linux`
  (`export/windows` sous Windows, `export/macos` sous macOS). Jusqu'au jalon 71, un jeu exporté
  sous Linux ne démarrait pas : la bibliothèque du moteur, rangée dans `lib/`, n'était pas copiée,
  et le .NET publié était celui de Windows (`win-x64` écrit en dur), que le jeu n'aurait de toute
  façon pas pu charger. Le runtime .NET est maintenant celui du système et du processeur de
  l'éditeur (`linux-x64`, `linux-arm64`, `win-x64`...).
- **Ce qu'un jeu Linux demande au système** : il ne lie que la glibc, `libm`, `libgcc_s` et
  `libstdc++` de GCC 14 (`GLIBCXX_3.4.32`, Ubuntu 24.04 ou plus récent). Le reste est chargé au
  lancement s'il est là : le chargeur Vulkan (`libvulkan1`, 1.3 ou plus récent) et un pilote
  Vulkan 1.3, indispensables ;
  Wayland ou X11 et leurs extensions, libdecor, le son (PulseAudio, PipeWire, ALSA, JACK), tous
  présents sur un bureau. Le .NET livré se passe d'ICU (`InvariantGlobalization`) ; il ne lui manque
  que `liblttng-ust`, que son traceur facultatif cherche. La glibc est la limite : un binaire
  demande les versions des fonctions de la glibc qui l'a compilé, et la 2.43 a donné de nouvelles
  versions à `acosf`, `sqrtf` et quelques autres. Exporté d'une Ubuntu 26.04, un jeu demande donc la
  glibc 2.43 ; exporté du moteur de la CI, construit sous Ubuntu 24.04, la 2.39. Le moteur de la CI
  est celui qui exporte pour le plus de systèmes.
- **Vérifié de bout en bout** : la CI exporte le bac à sable avec le moteur qu'elle vient
  d'empaqueter, comme depuis le téléchargement (code C++ et C# et shaders du projet compilés par
  lui), puis le joue une minute dans un conteneur `ubuntu:24.04` qui n'a que `libvulkan1` et
  `mesa-vulkan-drivers`, le dossier du jeu en lecture seule comme une fois installé :
  `scripts/play_exported_game.sh` liste ce que le jeu prend au système, le lance sans écran sur
  lavapipe, et vérifie qu'il joue sa scène de démarrage sans erreur ni plantage. Le jeu exporté est
  gardé 14 jours (`sandbox-linux-x64`), pour l'essayer sur d'autres machines. Sa première exécution
  a trouvé que le jeu refusait le chargeur Vulkan 1.3 d'Ubuntu 24.04 : sur la machine de la CI, les
  tests prenaient celui du SDK Vulkan, en 1.4 (voir *Rendu*).
- **Source des assets** : `asset::AssetSource` est l'interface que le jeu voit (réglages du projet,
  `find`, `assets`, `findByPath`, `loadArtifact`, `sceneText`). La base d'assets l'implémente
  pendant le développement, `asset::PackageReader` une fois le jeu exporté. Le lecteur mappe le
  paquet en mémoire (`core::MappedFile`) et décompresse un asset au chargement ; rien n'est
  importé au lancement du jeu.
- **Ce qui est exporté** : la scène de démarrage, les scènes cochées, et tout ce qu'elles
  référencent, de proche en proche (préfabs, maillages, matériaux, textures, autres scènes) en
  suivant les `asset(...)` des scènes et les références des données cuites ; plus les dossiers
  marqués « toujours inclus », pour les assets que le code charge lui-même. Un asset référencé mais
  absent est signalé par un avertissement, les assets intégrés (primitives) viennent du moteur.
- **Étapes** (`runtime/GameExport.hpp`) : le plan est fait sur le thread de la base d'assets
  (`planExport` : réglages, liste des assets et de leurs artefacts, scènes, dossiers, icône), puis
  l'export lui-même (`exportGame`) peut tourner ailleurs : compilation du code du jeu pour le build
  choisi, collecte des dépendances, écriture du paquet, copie du moteur, icône de l'exécutable. Le
  dossier de sortie doit être vide, absent ou un export précédent, qui est remplacé.
- **Builds du moteur** : un jeu exporté embarque les binaires d'un build du moteur ; son code est
  compilé contre le même (`DevexConfig.cmake` donne sa configuration). L'éditeur liste les builds
  trouvés à côté du sien (`out/build/x64-debug`, `x64-release`...) ; l'export se fait en Release par
  défaut, dans un dossier de build à part du code (`.devex/code/<configuration>`). Un moteur
  installé (voir *Moteur installé*) en est un aussi : l'éditeur qu'il contient compile le code des
  jeux et les exporte avec ses propres binaires.
- **Réglages du jeu** : `[window]` du `.dvxproj` (taille, plein écran, vsync, limite d'images,
  icône) ouvre la fenêtre du lecteur et du jeu exporté ; `[export]`, `[export_scene]` et
  `[export_folder]` gardent le dossier de sortie, la configuration, les scènes et les dossiers
  inclus, pour que l'éditeur et la ligne de commande exportent la même chose.
- **Interface** : *Project > Export Game…* montre l'exécutable, le dossier, la configuration, les
  scènes, les dossiers inclus, la progression puis le résultat, avec *Open Folder* et *Run Game*.
  L'export tourne sur son propre thread, après les imports et les compilations en cours.
  `devex-editor --export <projet.dvxproj> [--output <dossier>] [--configuration <Release|Debug>]`
  fait la même chose sans fenêtre, pour les scripts et l'intégration continue.
- **Icône** : une texture du projet ; l'export la redimensionne en 256 pixels pour la fenêtre (dans
  le paquet) et écrit les tailles 16 à 256 dans les ressources de l'exécutable
  (`platform::setExecutableIcon`, `UpdateResource` sur Windows).
- **Scènes du jeu** : `SystemContext::sceneToLoad` demande une scène depuis un système, chargée à la
  fin de la frame (physique recréée, systèmes `Start` rejoués) ; `Application::loadScene` la charge
  tout de suite. La version de l'API des jeux passe à 3.
- **Sans console** : le lecteur reste une application console, pratique pendant le développement ;
  l'export change seulement le sous-système dans l'en-tête de l'exécutable copié
  (`platform::setWindowedApplication`, qui lit et écrit des octets et marche donc depuis n'importe
  quel système). Un jeu fenêtré qui ne peut pas démarrer (paquet absent, GPU refusé) montre sa
  première erreur fatale dans une boîte de dialogue, avec le chemin du journal.

### Journal et plantages

- **Le problème** : `devex-player` ne laissait aucune trace. Un jeu qui s'arrêtait net ne disait ni
  pourquoi ni où, et le journal, écrit dans un tampon, disparaissait avec le processus.
- **Journal** : `core::LogFile` reçoit le journal dans un fichier dès la première ligne, et renomme
  celui du lancement précédent en `<nom>.previous.log` : c'est celui qui dit pourquoi le jeu s'est
  arrêté quand on le relance pour regarder. Chaque ligne est écrite sur le disque aussitôt (un
  processus tué de l'extérieur garde ainsi tout son journal), et le fichier reste lisible pendant
  que le programme tourne. Un projet joué écrit dans `.devex/logs/player.log` ; un jeu exporté dans
  `%APPDATA%\<Jeu>\logs\game.log`, toujours inscriptible même si le jeu est installé dans
  Program Files ; l'éditeur dans `%APPDATA%\Devex\Editor\logs\editor.log`.
- **Plantages** : `platform::installCrashHandler` attrape, pour tout le processus, ce qui le tuerait
  sans un mot : violations d'accès et autres exceptions matérielles, `abort`, `std::terminate`,
  appels de fonctions virtuelles pures et paramètres invalides du runtime C. Le rapport nomme
  l'exception, l'adresse fautive, puis la pile d'appels (`StackWalk64` de dbghelp) avec, pour chaque
  appel, le module et son décalage, la fonction et la ligne quand les `.pdb` sont à côté des
  binaires. Il va sur la sortie d'erreur et dans le journal, directement dans le fichier, sans
  passer par le logger qui pouvait être occupé au moment du plantage. Un **minidump** (threads,
  piles et mémoire qu'elles désignent, environ un mégaoctet) est écrit à côté du journal ; Visual
  Studio l'ouvre à l'endroit où le processus s'est arrêté. Tout ce que le gestionnaire utilise est
  réservé d'avance, et 64 Kio de pile lui sont garantis pour survivre à un débordement de pile.
  Le message du runtime C sur `abort` est coupé (`_set_abort_behavior`) : le rapport le remplace,
  et en Debug c'était une boîte de dialogue qui retenait le processus avant lui.
- **Plantages sous Linux** : le même rapport, par les signaux des fautes (`SIGSEGV`, `SIGBUS`,
  `SIGILL`, que lève le `__builtin_trap` d'une assertion avec GCC, `SIGFPE`, `SIGTRAP`), `SIGABRT` et
  `std::set_terminate`, sur une pile de signal de 256 Kio réservée d'avance. `backtrace` (glibc)
  donne les appels, à partir de l'instruction fautive lue dans le contexte du signal ; `dladdr`, le
  module et le décalage de chacun ; `addr2line` (binutils), la fonction et la ligne d'après les
  informations de débogage, ou au moins la fonction d'après tous les symboles du module : `dladdr` ne
  voit que ceux qu'il exporte, et rien des fonctions du programme lui-même. `addr2line` est cherché
  dans le `PATH` à l'installation du gestionnaire, puis lancé une fois par module dans un processus
  à part (`fork`, `execve` avec `LC_ALL=C`, car il traduit sinon « at » entre la fonction et la
  ligne) ; il lit en une seconde environ les 335 Mo de `libdevex-engine.so` en Debug. Sans lui, le
  rapport donne le symbole exporté le plus proche. Pas de minidump : le processus meurt ensuite de
  son signal, comme sans gestionnaire, et le système garde un core dump s'il est réglé pour
  (`ulimit -c`, apport, `coredumpctl`). Les journaux sont dans `~/.local/share` (`XDG_DATA_HOME`) :
  `Devex/Editor/logs/editor.log` pour l'éditeur.
- **Symboles** : les builds Release écrivent aussi leurs `.pdb` (`/Zi`, `/DEBUG` avec `/OPT:REF` et
  `/OPT:ICF`, donc le même code optimisé), sans que l'export les copie : les rapports des jeux livrés
  ne donnent que modules et décalages, que les `.pdb` gardés du build permettent de retrouver.
- **Plantages du jeu dans l'éditeur** : pendant Play, le code du jeu tourne sous une garde,
  `platform::runGuarded` : un plantage (accès mémoire invalide, division par zéro, `abort`,
  assertion, `std::terminate`) ou une exception que personne n'attrape termine la fonction gardée
  au lieu du processus, et rend le rapport que le gestionnaire de plantages aurait écrit, avec la pile
  nommée. Sous Linux, le gestionnaire de signaux saute à la garde (`sigsetjmp`/`siglongjmp`, que la
  glibc permet aussi pour sortir d'`abort`) et se réarme ; sous Windows, `__try`/`__except`, et les
  gestionnaires du runtime C (`abort`, `std::terminate`, appels virtuels purs, paramètres
  invalides) lèvent une exception que la garde attrape, le gestionnaire d'`abort`, que le runtime
  retire avant de l'appeler, étant remis ensuite. L'éditeur garde le gameplay de Play
  (`runGameplay` : pas fixes, Update, coroutines, systèmes C# et C++) et ses systèmes `Start` ; un
  plantage arrête la partie, la scène éditée revient intacte, le rapport va dans Output, le module
  C++ est rechargé depuis son fichier (ses variables globales ont pu être ce qui a cassé), et une
  fenêtre *The game crashed* dit ce qui s'est passé, prévient que l'éditeur a pu être atteint et
  propose *Save All Scenes*. Arrêter la partie fait tourner du code du jeu (`OnDestroy`,
  destructeurs des composants) : l'arrêt est gardé lui aussi, et s'il plante, la scène et les mondes
  du jeu sont laissés tels quels, jamais détruits, et le prochain Play en refait. Hors de
  l'éditeur, rien ne change : un lecteur ou un jeu exporté qui plante meurt avec son rapport.
- **Ce que la garde ne peut pas** : ce qui reste à moitié fait, puisque les destructeurs des frames
  quittées ne tournent pas et qu'un verrou tenu reste tenu (un plantage au milieu d'une allocation
  peut laisser le tas fragile, d'où l'avertissement) ; les plantages des autres threads (workers,
  audio), qui arrêtent toujours le processus ; et ceux du code natif appelé depuis le C# :
  `ManagedGame` pose un `CrashGuardBarrier` autour de ses appels au runtime .NET, car sauter
  par-dessus ses frames le laisserait cassé. Ces plantages-là arrêtent le processus avec leur
  rapport, comme avant. Les exceptions du C# restent attrapées par le C# lui-même.
- **Code du jeu périmé** : le lecteur vérifie, comme l'éditeur, que le module C++ a été compilé
  pour ce moteur (l'empreinte tient compte de la date de `devex-engine.dll`) et que l'assemblage C#
  est plus récent que ses sources et que `Devex.Managed.dll`. Sinon il les recompile avant d'ouvrir
  la scène, et refuse de démarrer si la compilation échoue. Charger un vieux module n'était pas
  seulement faux mais dangereux : un module enregistre ses composants par un modèle C++ compilé
  chez lui (`ComponentRegistry::add<T>`), qui écrit la structure `ComponentType` telle qu'il la
  connaît dans le registre du moteur. La version de l'API des jeux passe à 9 pour la même raison.
- **Catégories** (jalon 82) : chaque message porte la partie du moteur d'où il vient, qu'aucun appel
  n'a à nommer : le dossier de son fichier sous `engine/src/` (`render`, `asset`, `scene`,
  `runtime`, `tools`...), le programme sous `apps/` (`editor`, `player`), et `game` pour le code des
  projets et le C#. Un appel peut en nommer une autre (`DEVEX_LOG_INFO_IN("build", ...)`) : la
  sortie des compilateurs et ce que disent les builds vont dans `build`, les messages du chargeur
  Vulkan dans `vulkan`. Console et fichiers l'écrivent en colonne, après le niveau.
- **Niveaux** : `DEVEX_LOG` puis `--log-level` (éditeur et lecteur) donnent un niveau pour tout et
  des niveaux par catégorie : `debug`, `info,build=warning`, `warning,render=trace`
  (`core::configureLog`, qui ne change rien s'il ne comprend pas tout). Le test des macros, avant de
  formater quoi que ce soit, compare au plus bas niveau gardé quelque part ; une catégorie nommée
  par l'appel est testée exactement. Debug reste le défaut d'un build Debug, Info d'un Release.
- **Console** : en couleurs sur un terminal qui les montre (gris pour debug, jaune pour les
  avertissements, rouge pour les erreurs), jamais dans un fichier ou un tube ni quand `NO_COLOR`
  est défini ; pas sous Windows. Le même message revenu dans la seconde n'est écrit qu'une fois,
  suivi de « (the same, 2 more times) ». Le bruit du chargeur Vulkan (une couche installée deux
  fois) et l'icône que Wayland refuse passent en `trace`.
- **Output** : le filtre trouve aussi une catégorie par son nom (« render », « build ») ; la sortie
  d'une compilation se replie sous une ligne « Build output, 12 lines » qu'un clic déplie, ses
  avertissements et erreurs restant à part ; un message répété porte « (x3) ».

### Boucle de jeu et application

- Le moteur possède la boucle : un programme dérive de `devex::runtime::Application` et
  se lance avec `devex::runtime::run<MonApplication>(config)`. Les services (plateforme,
  fenêtre, entrées) sont disponibles de `onStartup` à `onShutdown`, pas dans le
  constructeur.
- Chaque frame : événements (`onEvent`), puis zéro ou plusieurs `onFixedUpdate` au pas
  fixe (60 Hz par défaut), puis un `onUpdate` avec le temps réel écoulé. Les systèmes
  `LateUpdate` suivent l'animation et l'interpolation physique, avant le rendu ; les caméras
  y suivent les positions réellement affichées. Cette phase ne tourne pas à l'arrêt ou en
  pause, sauf une fois avec la durée du pas quand on avance d'une frame.
- Le pas fixe accumule le temps en nanosecondes entières (aucune dérive) et borne une
  frame à 250 ms pour éviter la spirale de rattrapage. `interpolationAlpha()` donne la
  progression vers le pas suivant pour interpoler le rendu.
- Fermer la fenêtre principale ou recevoir une demande de l'OS termine la boucle.
  `maxFrameRate` limite les FPS ; une fenêtre minimisée tourne à 20 Hz au plus. L'éditeur se
  repose quand rien ne bouge (voir *Au repos* dans *Éditeur*).
- **Éditeur** (`ApplicationConfig::editor`) : l'éditeur est un mode de `Application`, pas un
  programme à part. `devex-editor` est une application vide lancée dans ce mode ; le code d'un
  jeu y arrive par son module de jeu. Une `Application` compilée avec son propre code peut aussi
  y entrer. Dans l'éditeur, `onStartup` et `onShutdown` s'exécutent normalement, mais `onEvent`,
  les mises à jour, les systèmes et `onRender` seulement **en mode Play**, entre
  `onPlayStarted` et `onPlayStopped`. `isEditor()` et `isPlaying()` le disent au jeu ;
  `requestQuit()` arrête alors le mode Play.
- **Mode Play** : Play copie la scène éditée (`Scene::clone`) et joue la copie, vue par sa caméra
  principale dans une vue à elle, à côté de la scène vue par la caméra de l'éditeur (voir
  *Viewport*) ; Stop la jette et retrouve la scène éditée intacte. Pause suspend les mises à jour,
  le pas à pas exécute un pas fixe. Le pas fixe repart de zéro à chaque Play.
- **Projets** : `Runtime` possède la base d'assets et en change quand l'éditeur ouvre un autre
  projet : les assets chargés sont libérés (`AssetManager::setDatabase`), la scène est vidée,
  puis la nouvelle base est ouverte. Un fichier déposé sur l'éditeur est copié dans
  `assets/imported`.

### Entrées

- `Input` expose un état interrogé par le gameplay : `isKeyDown`, `wasKeyPressed`,
  `wasKeyReleased`, boutons de souris, `mouseDelta`, `mouseWheel`. Les transitions
  durent exactement une frame : on les lit dans `onUpdate`, pas dans `onFixedUpdate`.
- Les événements (`KeyPressed`, `WindowResized`, `FileDropped`…) forment un
  `std::variant` reçu par `onEvent`.
- `Key` désigne une **position physique**, nommée d'après le QWERTY US, avec les valeurs
  des usages clavier USB HID. `Platform::keyLabel(Key::W)` renvoie « Z » sur AZERTY pour
  l'affichage.
- Perdre le focus relâche toutes les touches et boutons.
- **Manettes** : jusqu'à quatre manettes SDL, ouvertes et fermées quand elles sont branchées,
  interrogées comme le clavier (`isGamepadButtonDown`, `wasGamepadButtonPressed`, `gamepadAxis`,
  `gamepadLeftStick`). Les boutons portent le nom de leur place (South, East…) plutôt que la
  lettre imprimée dessus, les sticks passent une zone morte, et une manette débranchée relâche ce
  qu'elle tenait.
- **Sources d'entrée** : `platform::InputSource` nomme un contrôle dans les fichiers : `key:Space`
  (position physique, comme `Key`), `mouse:Left`, `pad:South`, `axis:LeftTrigger` (un axe de
  stick ou une gâchette), `stick:Left` (un stick entier). `displayName` donne un nom lisible
  indépendant de la disposition ; `Platform::keyLabel` reste celui qui suit le clavier.
- **Actions** : les jeux lisent des actions nommées (« Jump », « Move ») plutôt que des touches.
  Elles sont dans les **réglages du projet** (`[input_action]` du `.dvxproj`, une seule table par
  projet, comme l'Input Map de Godot) et s'éditent dans la page **Input** de *Project Settings*,
  désormais en onglets (General, Physics, Audio, Input). Une action est un **bouton** (appuyé ou
  non), un **axe** (de -1 à 1) ou un **vecteur** (une direction de longueur 1 au plus, y vers le
  haut) ; chaque liaison dit dans quelle direction elle pousse (`positive`, `negative`, `up`,
  `down`, `left`, `right`), un stick donne un vecteur entier. Plusieurs touches s'additionnent,
  bornées (deux touches en diagonale ne vont pas plus vite qu'une), et une **zone morte** par
  action s'ajoute à celle des sticks, la suite de la course étant ramenée de zéro à un. Un axe ou
  un stick poussé à mi-course enfonce une action bouton. Toutes les manettes jouent (un seul
  joueur) : pour un axe, celle qui pousse le plus.
- **Lecture** : `runtime::InputActions` lit les périphériques une fois par frame, avant les
  mises à jour fixes : `isDown`, `wasPressed`, `wasReleased` (une frame, comme `Input`), `axis`,
  `vector`. Les systèmes C++ l'ont dans `SystemContext::actions` (version de l'API des jeux 11),
  les applications dans `Application::inputActions()`, le C# dans `Input.IsActionDown`,
  `WasActionPressed`, `WasActionReleased`, `ActionAxis`, `ActionVector` (une action inconnue lève
  une exception en C# et lit zéro en C++ ; amorce C# en version 8). Le clavier ne compte plus
  pendant qu'un champ de l'interface prend du texte : taper un nom ne fait plus avancer le joueur.
- **Contextes** : chaque action appartient à un contexte (« Gameplay » par défaut, qu'un projet
  reçoit sans l'écrire) ou à aucun (toujours lue). Le code les active ou les coupe
  (`setContextActive`, `Input.SetContextActive`) ; les actions d'un contexte coupé lisent
  relâché, avec leur `wasReleased`. Ils démarrent comme le projet le dit et appartiennent au jeu,
  pas à la scène : ils gardent leur état d'une scène à l'autre.
- **Réaffectation** : `listen(action, liaison)` (`Input.ListenForBinding`) attend la prochaine
  touche ou le prochain bouton et le met à la place de la liaison : une liaison clavier ou souris
  prend une touche ou un bouton de souris, une liaison de manette un bouton de manette ; Échap
  abandonne. Pendant l'attente, les actions lisent relâché, et la touche qui répond ne fait rien
  d'autre (ni l'action, ni le bouton de l'interface qui a le focus). `rebind`, `resetBindings`,
  `bindingLabel` (la touche telle que le clavier l'imprime) complètent l'API. Les sticks et
  gâchettes se choisissent dans les réglages du projet, pas par écoute.
- **Sauvegarde** : les liaisons qui diffèrent du projet vont dans `input.dvx`, dans le dossier de
  l'utilisateur au nom du jeu (`%APPDATA%\<jeu>` sous Windows, celui des journaux d'un jeu
  exporté ; `ApplicationConfig::userDirectory` le remplace), écrit dès qu'elles changent et relu
  au lancement ; celles que le projet n'a plus sont ignorées. Un jeu sans action n'y crée rien.
  Jouer dans l'éditeur et le jeu exporté partagent donc les liaisons du joueur.
- **Éditeur** : l'onglet Input Map crée les actions par nom, par Add ou Entrée, et les présente
  repliées avec leur type et leur nombre de liaisons. Recherche par nom d'action ou touche,
  commandes d'ajout/suppression dans l'en-tête, propriétés et liaisons regroupées ; contextes
  facultatifs en bas. Les actions dépliables montrent nom, genre, contexte, zone morte et liaisons
  choisies dans une liste filtrable par
  appareil (les touches sous leur nom sur ce clavier, « Z (W) » en AZERTY) ou par écoute de la
  prochaine touche ou du prochain bouton de manette. Les changements s'appliquent au prochain
  lancement du jeu. Le bac à sable joue Move, Look, Jump, Run et Fly par actions, coupe
  « Gameplay » tant qu'un menu est ouvert, et son écran de réglages réaffecte Sauter.

### Globals / Autoloads (2 novembre 2026)

- `Project::globals` contient des scènes nommées, ordonnées et activables. Le source `.dvxproj`
  garde une section `[global_scene name="GameState" path="res://assets/globals/State.dvxscene"
  enabled=true]` par entrée, au format de projet 1. Noms identifiants uniques, chemins de scène
  sous `res://assets/` ; la validation est partagée par le lecteur, la sauvegarde et l'éditeur.
- Le runtime instancie les globals comme des scènes imbriquées avant le démarrage du jeu, dans
  Play et dans le lecteur. Le marqueur interne `GlobalRoot` identifie leur nom indépendamment du
  nom affiché de l'entité. C++ `runtime::findGlobal`, C# `Globals.Find` retournent cette racine.
  Un global peut porter des scripts C# ou des composants C++ ; il n'est pas injecté dans le
  document édité. Stop puis Play repart des sources. Les globals ne sont pas des ressources
  chargées paresseusement : leurs entités et ressources restent présentes pendant le jeu.
- Au changement de niveau, les racines globales et leurs descendants gardent leurs handles et
  composants ; seul le niveau est remplacé. Les UUID du niveau sont vérifiés contre ceux des
  globals avant toute destruction. Audio, animation et interface conservent leurs mondes.
  Physique et navigation sont recréées pour que les requêtes du nouveau niveau ne rencontrent
  aucun corps du précédent ; les transforms et vitesses des globals restent dans leurs composants.
  Les objets C# existants gardent leurs champs privés et Started ; les nouveaux composants
  démarrent normalement. Au premier Start, la hiérarchie ordonne aussi les démarrages entre types
  C# : globals de haut en bas, puis niveau. Les systèmes C++ Start restent exécutés par niveau ;
  les coroutines C++ sont annulées parce qu'elles peuvent emprunter de la mémoire du niveau.
- Un snapshot garde `GlobalRoot`. Restaurer une sauvegarde recrée le monde normalement et adopte
  les globals du snapshot au lieu de les instancier deux fois. Le plan d'export ajoute les
  globals activés à ses racines de dépendances, en conservant le niveau de démarrage en premier.
  API native 38 pour `Project` agrandi ; bootstrap managé 27 pour FirstRoot et FindGlobal.
- Les fenêtres de réglages sont plus spacieuses, avec navigation à icônes, catégories à onglets
  dans Project Settings et bouton Close. La recherche par mots se recalcule aux changements,
  indexe les libellés en une passe et révèle temporairement les replis. Les contrôles du formulaire
  déclarent leurs deux ancres et leurs décalages : les valeurs par défaut de UiRect centrent
  l'élément et ne conviennent pas à une barre en haut. Une régression GPU vérifie la disposition
  de Project/Editor Settings à 800×600 et 1600×1000. Les poubelles utilisent un canevas SVG entier
  dans une cible plus grande, sans le second padding qui réduisait leur dessin.

### Palette de peinture Tilemap dans l'inspecteur (déplacée dans le panneau Tiles le 2026-12-17)

- La palette Tiles de Paint affiche une texture source entière et conserve les rectangles en
  pixels des sprites. Elle ne compacte plus les tiles en vignettes séparées : les trous, les
  marges et les pièces voisines d'une planche restent à leur place. Les sources multiples sont
  séparées par une liste Source ; les variantes superposées et les sprites indisponibles restent
  accessibles dans Tile. Une animation utilise une position stable sur la planche, sans déplacer
  la sélection quand ses frames jouent dans la carte.
- `TileAtlasPalette` garde le zoom centré sur le pointeur et borne le déplacement milieu/droit.
  Fit rétablit la vue entière ; Grid ajoute seulement des repères facultatifs, sans boutons ni
  fonds par tile. Le cadre capture la molette pour éviter de déplacer l'inspecteur en zoomant.
  Les contours sont des UiLine au-dessus de l'image, lisibles même avec un intérieur transparent.
- Le cache de sources suit le tileset et la révision des imports, avec une relance différée des
  métadonnées indisponibles. Une seule image est dessinée par source ; les repères optionnels
  ne sont créés que pour les régions visibles assez grandes. La résolution du clic respecte les
  identifiants stables et les bords semi-ouverts ; en cas de recouvrement la plus petite région
  est prioritaire. Les outils de peinture et leurs commandes d'annulation sont conservés.
- Des tests vérifient les trous, l'ordre arbitraire des IDs, les sources multiples, variantes et
  sprites absents, le zoom/pan, puis une régression GPU choisit une tile sur la planche, la peint
  dans la scène et annule le trait.
- Le cadre conserve UiButton pour être une cible de survol dans l'UI, mais ses couleurs de
  survol/appui/désactivation sont blanches et son fadeTime nul. Les tints par défaut du bouton
  faisaient varier le fond clair/foncé. Le style field garde son fond sans modifier ces couleurs
  de bouton. La régression compare aussi ce fond pendant plusieurs clics.

### Nouvelles scènes vides et changements de document immédiats

- Les scènes 2D et 3D commencent sans entité. Leur type reste enregistré pour ouvrir le bon
  écran ; les caméras et les éléments de démonstration ne sont plus ajoutés automatiquement.
  Cela s'applique aussi à la scène de départ créée avec un projet. Les préréglages du catalogue
  restent disponibles pour construire volontairement sa scène.
- Le viewport suit l'identifiant stable de l'onglet actif, y compris lors d'une fermeture ou
  d'un changement de projet. À chaque changement, `Renderer::resetSceneHistory` invalide le
  TAA et le mouvement antérieurs, ainsi que toutes les mesures de luminance en attente de
  l'image principale. La première mesure de la nouvelle scène fixe son exposition directement,
  puis l'adaptation normale reprend. Le flag est échangé avec ViewState afin qu'une vue de jeu
  ou une capture de probe ne consomme pas la remise à zéro du viewport.
- Un test GPU d'exposition vérifie l'absence de mesure de l'ancienne scène et le passage direct
  à la première mesure de la nouvelle, même avec la vitesse d'adaptation à zéro.

### Sauvegardes et réglages du joueur

- **Dossier du joueur** : ce que le joueur garde va dans `%APPDATA%\<jeu>` (le nom du projet ;
  `ApplicationConfig::userDirectory` le remplace, pour les tests) : `saves/`, `settings.dvx`,
  `input.dvx`. Jouer dans l'éditeur et le jeu exporté partagent donc ce dossier, comme le
  `user://` de Godot ; *Project > Open Player Data Folder* l'ouvre, et le supprimer fait repartir
  en nouveau joueur. `platform::userDataLocation` le trouve sans le créer : rien n'est écrit
  tant que le jeu ne garde rien.
- **Sauvegardes** (`runtime::SaveGames`, `SystemContext::saves`, `Saves` en C#) : une sauvegarde
  est un **objet du jeu** décrit comme un composant (struct réfléchie en C++, classe aux champs
  publics en C#, avec listes, énumérations, vecteurs et assets), écrit par ses champs dans un
  **emplacement** nommé (`"1"`, `"auto"`, `"quick"`) : `saves/<emplacement>.dvxsave`, au format
  texte du moteur, avec un en-tête (type, version donnée par le jeu, libellé, date, temps de jeu,
  scène). Côté C#, l'objet passe par une disposition en mémoire créée pour son type, comme pour
  les composants : un seul format pour les deux langages. Les champs que le type n'a plus sont
  ignorés et les nouveaux gardent leur valeur par défaut ; la version dit au jeu le reste.
- **Scène sauvegardée** : par défaut, la sauvegarde garde aussi la **scène qui joue**, telle que son
  fichier l'écrirait (entités créées et détruites, positions, champs des composants, instances de
  préfabs). La charger la remet à la place de la scène courante à la fin de la frame ; ses systèmes
  Start voient alors l'emplacement (`SaveGames::restoredSlot`, `Saves.RestoredSlot`) pour ne pas
  remettre à zéro ce que la sauvegarde a rapporté. Ce que les champs privés du C#, la physique en
  cours (vitesses) ou les sons tiennent n'est pas gardé.
- **Miniature** : une sauvegarde demande une petite image de la frame suivante,
  `Renderer::requestCapture` : la scène est tonemappée une seconde fois dans une image de 320×180
  au plus, sans l'interface ni les outils, copiée vers le CPU et écrite en PNG à côté de la
  sauvegarde deux frames plus tard. `SaveGames::thumbnail` (`SaveSlot.Thumbnail`) en fait une
  texture qu'une `UiImage` affiche (`AssetManager::setTexture`), refaite quand la sauvegarde change.
- **Image de la fenêtre** (jalon 78) : `Renderer::requestWindowCapture` copie la fenêtre entière
  telle que la frame suivante la présente, interface et outils compris, quand la surface le permet
  (images du swapchain en `TRANSFER_SRC`), sinon répond d'une image vide. `devex-editor <projet>
  --screenshot <image.png>` l'écrit une fois les assets chargés et dessinés, puis quitte, et le test
  caché *Editor pictures* photographie l'éditeur dans plusieurs états : de quoi juger l'apparence de
  l'éditeur sans personne devant (avec `SDL_VIDEO_DRIVER=offscreen`, sans fenêtre à l'écran).
  `devex-editor <projet> --profile <rapport.txt>` (jalon 79) mesure 240 frames de la fenêtre au
  repos et écrit la moyenne des zones du CPU et des passes du GPU, puis quitte : où passe le temps
  d'une frame sur la machine qui l'exécute, scène dessinée comprise, ce que le banc d'essai des
  tests (sans assets) ne voit pas.
  L'image de la fenêtre a montré que sur un écran sans sRGB (surface hors écran en `R8G8B8A8_UNORM`), les panneaux
  dessinaient leurs couleurs comme de la lumière sans les encoder, presque noires : l'interface les
  encode désormais elle-même dès que l'image ne le fait pas.
- **Sûreté** : écriture atomique ; la sauvegarde précédente de l'emplacement reste à côté
  (`.bak`), et un fichier abîmé la fait charger à sa place. Les noms d'emplacements sont limités
  (lettres, chiffres, espaces, tirets, points, soulignés). `slots()` liste les sauvegardes, la plus
  récente d'abord ; le temps de jeu reprend celui de la sauvegarde chargée.
- **Réglages du joueur** (`runtime::PlayerSettings`, `SystemContext::settings`, `PlayerSettings` en
  C# pour ne pas se heurter aux champs nommés « Settings » des jeux) : le moteur garde lui-même le
  plein écran, la synchronisation verticale et les volumes (Master et groupes), plus les valeurs
  que le jeu range par clé (booléens, entiers, nombres, textes : langue, sensibilité…), dans
  `settings.dvx`, écrit dès qu'ils changent et relu au lancement. Les volumes du joueur
  **multiplient** ceux du projet et du code du jeu (`AudioEngine::setPlayerGroupVolume`) : un jeu
  peut baisser sa musique pendant un dialogue sans perdre le choix du joueur ; l'éditeur remet les
  siens à 1 à l'arrêt. Le plein écran s'applique aussitôt hors de l'éditeur, la synchronisation
  verticale au lancement suivant (le lecteur les lit avant d'ouvrir sa fenêtre).
- **Bac à sable** : son écran de réglages garde volume, plein écran et nom ; le menu pause
  sauvegarde (le bouton dit « Sauvegardé ») et le menu principal montre la dernière sauvegarde,
  avec sa miniature, son libellé, sa date et le temps de jeu, que « Continuer » reprend. La version
  de l'API des jeux passe à 12, celle de l'amorce C# à 9.

### Outils

- **Module `Tools`** : panneaux faits avec `Devex::Ui`, indépendants de Vulkan, affichés en
  overlay dans toute application avec **F1** (`ApplicationConfig::enableTools`, actif hors
  Release), ou autour du viewport de l'éditeur (`ToolsMode::Editor`).
- **Panneaux** (noms de Godot) : *Scene*, l'arbre des entités (icône colorée selon les
  composants, guides fins des enfants à leur parent, filtre, bouton *+* qui ouvre la fenêtre de
  création, glisser-déposer avant, dans ou après une entité, double-clic pour cadrer, F2 pour
  renommer dans la ligne, flèches du clavier ; au bout de chaque ligne l'œil qui la masque dans la
  vue, l'icône qui ouvre le préfab d'une instance et celle qui ouvre le code d'un composant du jeu)
  ; *Inspector*, généré par la réflexion (nom, UUID, une section repliable par
  composant avec son icône et un menu pour le retirer, propriétés sur deux colonnes, vecteurs
  aux lettres x, y, z colorées, angles en degrés, *Add Component* qui ouvre la même fenêtre) ;
  *FileSystem*, l'arborescence `res://` des sources (icône par type, état d'import, menu :
  ouvrir, placer, scène de démarrage, réimporter, copier le chemin, afficher dans l'explorateur,
  créer une courbe, des animations de sprite, un tileset ou un animator dans un dossier ; les
  flèches parcourent l'arbre, Entrée ouvre ; une entité de l'arbre de scène lâchée sur un dossier
  y devient un préfab, comme Godot enregistre une branche lâchée sur son FileSystem ; F2 ou
  *Rename* renomme une ligne en place, l'extension gardée ; un fichier ou un dossier glissé sur un
  dossier y va, et *Move To...* choisit le dossier dans une liste en arbre ; les scènes et textes
  ouverts, le fichier de code choisi et les dossiers ouverts du panneau suivent) ; *Output*
  (police à chasse fixe, recherche, compteurs par niveau qui servent de filtres, texte choisi à la
  souris sur plusieurs lignes et copié, double-clic sur un mot, menu Copy, Select All, Clear) ;
  ces deux-là sont faits avec `Devex::Ui` (voir *Une seule interface, deux usages*) ;
  *Statistics*. Les panneaux n'ont pas de bouton de fermeture : le menu *Editor > Panels* (ou
  *View* sur l'overlay) les affiche. La disposition du dock est sauvegardée dans chaque projet
  (`.devex/editor.dvx`) ; *Reset Layout* la restaure.
- **Navigation du FileSystem** : recherche par mots, sans tenir compte de la casse, dans les chemins
  des assets, les noms des sous-assets et les scripts des dossiers repliés. Ctrl+F prend le champ ;
  Entrée passe aux résultats, les flèches/Home/End/Page Up/Page Down les parcourent sans ouvrir un
  script à chaque ligne, Entrée active le fichier. La croix du champ ou Échap rétablit l'arbre et
  sa position de défilement. Les lignes restent virtualisées. `AssetDatabase::revision()` invalide
  le cliché des sources et dossiers aux scans, imports et changements du projet ; les images de
  survol et les sélections réutilisent le tri et l'arbre tant qu'ils sont valides. Les dossiers de
  code sont revérifiés une fois par seconde pour les changements externes ; créations et
  déplacements faits dans l'éditeur invalident immédiatement leur cache. `bin`, `obj` et les
  dossiers cachés sont exclus.
- **Fermetures de l'éditeur** : scènes, panneaux fermables, réglages, catalogue de création et
  documents de Devex Script partagent `PanelBuilder::closeButton`. Une cible d'environ 25 points
  pour une police de 14, une croix centrée d'environ 11 points, un fond au survol et une infobulle ;
  le titre réserve sa place dans une fenêtre. Les dialogues de sauvegarde restent ceux des scènes
  et documents, indépendants du dessin du bouton.
- **Référence Godot 4 Modern (2 novembre 2026)** : les réglages du Godot local de référence
  utilisent Modern/Default, base sRGB `(0.161, 0.161, 0.161)`, accent `(0.337, 0.620, 1)` et
  contraste `0.3`. Le préréglage `godot_4` reprend cette palette et devient le défaut ; les
  préréglages et couleurs enregistrés restent lisibles. Inter normale/grasse, distribuée sous
  SIL OFL avec sa provenance dans `third_party/fonts/SOURCES.md`, remplace Noto Sans pour
  l'interface ; JetBrains Mono reste celle du code. Espacements compacts, fonds de composants
  communs, en-têtes discrets et dialogues à rayon 4. `EditorUiKit::refreshTheme` compare toute
  la palette dérivée : un changement de contraste seul actualise aussi les champs et menus.
- **Menus et catégories de l'inspecteur** : les listes de choix des outils utilisent
  `UiWorld::setDropdownStyle` : hauteur minimale d'une ligne de 2,1 em, largeur minimale de 14 em,
  marges, cadre, ombre et coche indépendante du survol. Le champ fermé prend le fond des champs
  et un chevron dessiné par deux traits. La largeur des libellés est mesurée à l'ouverture, et
  la géométrie commune au dessin et aux clics se replace dans la zone des popups ; le nombre de
  lignes visibles diminue si la fenêtre est trop petite. Les marges ne sélectionnent rien ;
  molette, flèches, Entrée et Échap restent utilisables, même dans l'inspecteur qui désactive
  normalement la navigation de focus. Un repère indique la portion d'une longue liste affichée.
  Les jeux gardent par défaut les dimensions de leur contrôle ; ils peuvent choisir ce style
  sans ajouter de champs sérialisés à `UiDropdown`. API native du jeu **36** (`UiWorld` agrandi).
  Les catégories de composants centrent icône et titre sur un fond plus marqué. Les groupes
  gardent des titres gras, un séparateur et des propriétés en retrait avec un guide vertical.
  Tous les 78 types intégrés ayant des champs visibles déclarent des groupes adaptés à leur rôle,
  de Camera et des lumières à la physique 2D/3D, l'animation, l'audio, la navigation et l'interface.
  Cela ajoute des métadonnées sans réordonner les champs ni modifier les valeurs sérialisées.
  Tilemap regroupe Rendering/Lighting/Material, SpriteRenderer Drawing/Ordering/Lighting/Material ;
  les outils Paint, Sculpt and Paint et Baking Tools ont aussi un vrai groupe repliable.
  L'état de ces groupes utilise les mêmes clés de repli que les autres sous-sections et le filtre
  les révèle temporairement. Un test parcourt le registre et refuse tout champ intégré visible
  sans groupe ou tout nom de groupe dupliqué dans son composant.
  Les pages de ressources partagent ces séparateurs : matériaux (Albedo, Normal Map, etc.),
  import des images/modèles/audio, courbes, Sprite Frames, Tilesets et contrôleurs d'animation.
  `FormUi::activeGroup` rattache les lignes suivantes au groupe courant ; les titres de cartes
  sont mesurés après leurs mises à jour et centrés même sans icône. Les boutons d'import ont une
  carte **Import Changes** indépendante, conservée avec les propriétés trouvées par le filtre.
  Les composants personnalisés sans métadonnées utilisent **Properties**. C# expose
  `[Group("Nom")]` : le champ portant l'attribut ouvre un groupe, les suivants y restent jusqu'au
  prochain attribut. Le descripteur managé transmet son nom échappé à `DynamicField::group`,
  recopié dans `FieldInfo` ; API native **37** pour ce changement de structure. Les formats de
  scène et la table des appels d'interop C# restent inchangés.
- **Filtre de l'inspecteur** : recherche par mots dans composant/groupe/libellé, avec le même
  comparateur ASCII que FileSystem. Le résultat est recalculé à la saisie ou à la reconstruction
  de la page, et les valeurs numériques transitoires ne sont pas indexées. Les groupes trouvés
  s'ouvrent sans modifier `folded` ; effacer ou Échap rétablit ce choix. Deux commandes replient
  ou déplient toutes les sections et groupes. Le changement de taille de police reconstruit
  aussi la barre de l'inspecteur. Aucun réglage ni composant du jeu n'est changé par ce filtre.
- **Entrées** : quand les outils utilisent le clavier ou la souris
  (`Platform::setToolsInputCapture`), les appuis et mouvements de ce périphérique n'atteignent
  plus `Input` (les relâchements si), alors que `Platform::toolsInput` les voit tous ; les
  événements restent transmis à `onEvent`. Ouvrir les outils libère la souris capturée.
- **Annulation** : chaque modification est une `Command` qui désigne les entités par UUID et
  les champs par leur nom enregistré ; les valeurs sont des `TextValue`. Un glissement
  continu devient une seule étape, enregistrée au relâchement. Supprimer une entité garde
  un instantané de son sous-arbre (`saveEntityTree`) pour la restaurer à la même place avec
  ses UUID. Ctrl+Z / Ctrl+Y (ou Ctrl+Maj+Z) ; une commande devenue impossible (entité
  disparue) est retirée de l'historique.
- **Composition** : les outils posent leurs images (la vue, les panneaux) et leurs fonds dans la
  couche des outils du `RenderWorld` (`EditorHosts::compose`), après que les panneaux ont dessiné
  les leurs ; le renderer la dessine en dernier sur le backbuffer. Une image garde sa taille en
  pixels, posée sur la grille de la fenêtre.
- **Espace des couleurs** : les couleurs du thème et le lissage des lettres sont pensés en sRGB.
  Quand le pilote le permet (`VK_KHR_swapchain_mutable_format`, présent sur les GPU de bureau), la
  swapchain sRGB est aussi vue en UNORM : la couche des outils y dessine et y mélange en espace
  d'affichage, et lit l'image du viewport et des surfaces par une vue UNORM de la même façon
  (`ImageConfig::alternateFormat`). Le texte garde alors sa graisse et ses bords. Sinon, le
  matériel encode les couleurs en écrivant dans la vue sRGB.
- **Thème** (`src/tools/Theme`) : inspiré de Godot. Tout dérive d'une couleur de base, d'un accent
  et d'un contraste : fond extérieur (barres, espaces entre panneaux, barre d'onglets) plus foncé
  que les panneaux, champs et listes plus foncés encore (plus clairs sur fond noir ou clair),
  boutons légèrement éclaircis, sélection et onglet actif à l'accent. Préréglages *Godot 4 Modern*
  (défaut), *Gray*, *Blue gray* (le thème classique de Godot 4), *Black (OLED)* et *Light*. Couleurs d'icônes par
  type comme les nœuds de Godot : entités et maillages rouges, lumières jaunes, caméras violettes,
  environnement cyan, code du jeu vert, dossiers bleus, matériaux orange. Arrondis de 4 px,
  lignes d'arbre, onglet actif surligné. L'échelle suit celle de l'écran (`Window::displayScale`)
  ou un réglage, et s'applique entre deux frames, aussi quand la fenêtre change d'écran.
- **Mesures** (`ThemeMetrics`) : l'espacement du thème de l'éditeur de Godot, une marge de base de
  4 points d'où viennent les autres, multipliée par l'échelle. À 100 % et en 14 points : ligne de
  texte 17, barre de menus 32 (boutons plats et séparation de la barre du haut de Godot), barre
  d'état 28, onglets des docks 29, 4 entre les emplacements du dock et à l'intérieur des panneaux,
  titre des modales 23 avec un bord de 4. Avant, ces tailles venaient du style d'ImGui : 32, 32,
  31, 5, 8 et 37.
- **Viewport** (`ViewportSettings`, jalon 91) : page dédiée d'Editor Settings, enregistrée dans
  `[viewport]` des réglages utilisateur. Taille des poignées et des icônes, épaisseur des poignées
  et des traits, couleurs des axes et du survol, unité, opacité et couleurs de grille ; visibilité
  par catégorie. Les boutons de grille, d'icônes et de collisions partagent ces valeurs. *Reset to
  Defaults* réinitialise la page choisie ; Theme et Display gardent désormais les réglages de
  l'autre. Les sous-sections des composants ont des séparateurs et titres gras, sans cartes
  supplémentaires (`FormUi::addGroup`), y compris les paramètres de shader par instance.
- **Polices** : Inter (normal et gras) et JetBrains Mono, versionnées dans `third_party/fonts`
  (licence SIL OFL) et copiées dans `bin/resources/fonts`, importées comme les polices des jeux
  (atlas de distances). Les tailles se règlent en points comme dans Godot (14 par défaut) ; la
  ligne entière d'une police mesure sa taille multipliée par sa hauteur de ligne (1,21 pour
  Inter), ce qui donne l'unité des panneaux : un point de texte à l'échelle de l'interface.
- **Icônes** (`src/tools/Icons`) : 107 icônes Lucide 1.47.0 (licence ISC, `third_party/lucide`) et le
  logo Devex (`engine/resources/icons/devex.png`), copiés dans `bin/resources/icons`. Chaque icône
  est un caractère de la zone à usage privé (U+E000 et suivants), que les panneaux montrent comme
  une image dessinée depuis le SVG avec plutosvg. Les icônes s'écrivent donc dans les textes de
  l'éditeur (menus, onglets, boutons), restent nettes à toute échelle et prennent la couleur du
  texte ; le logo PNG garde ses couleurs,
  sa transparence et ses proportions. Le même logo est intégré aux exécutables Windows de
  l'éditeur et du lecteur (`devex.ico`, groupe 1, langue neutre), puis chargé par SDL pour la
  fenêtre et la barre des tâches. `tools/generate-brand-icon.ps1` régénère les sept tailles de
  l'ICO à partir du PNG original. Un export avec une icône de projet remplace ce groupe. La liste
  `DEVEX_EDITOR_ICONS` fixe les noms et l'ordre ; un test vérifie que chaque fichier existe.
- **Réglages de l'éditeur** : fenêtre *Editor Settings* (menu *Editor* ou bouton *Settings* du
  gestionnaire) : préréglage, couleurs de base et d'accent, contraste, échelle de l'interface
  (automatique ou de 75 à 250 %), tailles des polices, retour aux valeurs par défaut. Appliqués en
  direct et enregistrés pour l'utilisateur dans `%APPDATA%/Devex/Editor/editor.dvx` (section
  `[theme]`, avec la liste des projets). L'overlay F1 des jeux prend le thème par défaut. La page
  *Display* a aussi *Update Continuously* (voir *Au repos*).

### Profileur

- **Le besoin** : savoir où passe le temps d'une image (phases du moteur, systèmes du jeu, code
  C#, passes du GPU) et ce que pèsent les assets chargés, sans quitter l'éditeur ni installer
  d'outil. Choix : un profileur **maison**, montré dans un panneau *Profiler* ; Tracy et Perfetto
  ont été écartés pour l'instant (dépendance, fenêtre à part), un export au format de Perfetto
  pourra venir.
- **Enregistrement** (`core::profiler`, module Core) : des zones nommées qui s'emboîtent, ouvertes
  et fermées sur n'importe quel thread (`DEVEX_PROFILE_SCOPE("Physics")`, ou `ProfileScope`), et
  rassemblées par image entre `beginFrame` et `endFrame`. Chaque thread empile ses zones ouvertes
  sans verrou ; une zone terminée rejoint l'image sous un verrou court. Une zone appartient à
  l'image pendant laquelle elle se termine. Les 300 dernières images sont gardées (environ cinq
  secondes) ; en pause, les images sont encore mesurées mais plus gardées, ce qui fige
  l'historique. Une image gardée ne change plus : les temps GPU qui arrivent plus tard la
  remplacent par une copie, et le panneau lit sans verrou celle qu'il tient.
- **Seulement quand on regarde** : l'enregistrement est coupé tant que le panneau *Profiler* est
  fermé (dans l'éditeur, ou dans les outils F1 d'un jeu) ; une zone coûte alors un test de
  drapeau. Le panneau a un bouton de fermeture et s'ouvre par *Editor > Panels* (*View* sur
  l'overlay) ; une disposition sauvegardée avant lui le place à côté de *Output*.
- **Noms** : un littéral, ou `profiler::intern` pour un nom construit à l'exécution (systèmes,
  zones du C#), dont le texte vit aussi longtemps que le processus : une zone ne copie qu'un
  pointeur. Les tableaux regroupent les zones par texte.
- **Threads** : celui des images est *Main* ; les workers de `core::JobSystem` sont *Worker 1*,
  *Worker 2*… (`nameThread`) et chaque job est une zone *Job* ; les threads jamais nommés partagent
  la voie *Other threads*.
- **Ce que le moteur mesure** : les phases de la boucle (événements, assets, code du jeu, éditeur,
  outils, limite d'images, animation, interface, transformations, interpolation de la physique,
  audio, gameplay, pas fixe, physique, `onUpdate`, rendu) ; chaque système, sous son nom ; dans le
  rendu, l'extraction de la scène, les overlays de l'éditeur, le dessin de l'interface, l'attente
  du GPU, l'environnement, l'acquisition de l'image, les matériaux, les lumières (clusters et vues
  d'ombre), les os, les données de scène, l'enregistrement et l'envoi des commandes, la
  présentation.
- **GPU** : le render graph appelle un marqueur avant chaque passe et une fois après la dernière
  (`RenderGraph::PassMarker`) ; le renderer y écrit un timestamp (`vkCmdWriteTimestamp2`, un pool
  de 128 requêtes par image en vol) et lit les résultats après avoir attendu la fence de cette
  image, quelques images plus tard : `profiler::reportGpu` les rattache à l'image qui les a
  enregistrés. La fin d'une passe est le début de la suivante, barrières comprises ; les temps sont
  comptés depuis le début de l'image sur le GPU. Une file qui ne sait pas écrire de timestamps
  (`timestampValidBits` nul) n'a que les mesures du CPU.
- **C#** : `using (Profiler.Scope("Find a path")) { ... }` mesure une zone du jeu, qui s'affiche à
  côté de celles du moteur ; `Profiler.IsEnabled` dit si l'on enregistre. Le moteur mesure déjà
  chaque type de composant C#, chaque système C# et la copie des champs à l'entrée et à la sortie
  des phases. Un nom ne passe au moteur qu'une fois, gardé en UTF-8. `NativeApi` gagne
  `profileEnabled`, `profileBegin` et `profileEnd` (version 6 de l'amorce).
- **Le panneau** : en haut, pause et reprise, effacement et résumé de l'image choisie (CPU, dont
  le travail, et GPU). Puis une barre par image, la plus récente à droite : le travail en couleur,
  l'attente pâle au-dessus (limite d'images, attente du GPU, acquisition, présentation), en vert
  jusqu'à 60 Hz, orange jusqu'à 30 Hz, rouge au-delà, à l'échelle de l'image la plus longue
  montrée. Dessous, la chronologie de l'image : une voie par thread, les zones emboîtées sous
  celle qui les contient, les attentes en gris, puis la voie du GPU ; la molette zoome autour du
  pointeur, un glisser déplace, un double clic revient à l'image entière, une infobulle donne le
  temps et la part de l'image. À droite, les onglets *CPU* (arbre par thread : temps total, temps
  propre, appels), *GPU* (passes de la plus longue à la plus courte, celles du même nom
  additionnées, part de l'image) et *Memory*. Pendant l'enregistrement, l'image montrée est la
  plus récente dont le GPU est connu, reprise deux fois par seconde pour que les chiffres se
  lisent ; un clic sur une barre met en pause sur cette image. Côte à côte dans un panneau large,
  l'un sur l'autre dans un panneau haut.
- **Mémoire des assets** : `AssetManager::memoryReport` donne, par type, le nombre d'assets et ce
  qu'ils prennent dans la mémoire du processus et dans celle du GPU, puis les plus lourds :
  maillages (sommets, indices et poids envoyés au GPU, et la copie gardée sur le CPU pour les
  colliders et le skinning), textures (tous leurs niveaux), polices (atlas et glyphes), sons
  (échantillons décodés), animations, modèles, textes des scènes. Ce sont des estimations tirées
  des données envoyées, pas des allocations de VMA ; la mémoire GPU totale du moteur est rappelée
  à côté. Relu deux fois par seconde tant que l'onglet est affiché.
- **Coût observé** : dans l'éditeur du bac à sable en Debug, ouvrir le panneau fait passer une
  image d'environ 8,2 à 9,8 ms, surtout pour dessiner la chronologie et l'arbre ; en Release,
  toute la phase *Editor* reste autour de 0,3 ms panneau ouvert.

### Éditeur

- **Fenêtre** : disposition de Godot. Barre du haut : logo, menus *Scene*, *Edit*, *Project*,
  *Editor*, *Help* (avec icônes), nom du projet au centre, état du code du jeu et boutons Play,
  Pause, Stop et pas à pas à droite. *Scene* en haut à gauche, *FileSystem* en bas à gauche,
  *Inspector* à droite, *Output* et *Statistics* sous le viewport ; barre d'état en bas (imports
  en cours ou nombre d'entités, avertissements et erreurs de la sortie, FPS, version). Le titre
  donne la scène, `*` si elle a des modifications non enregistrées, le projet et l'état de jeu.
  La barre de titre du système passe en sombre et prend la couleur du fond (DWM, Windows 11).
  Sous Linux, c'est celle du bureau, ou celle que libdecor dessine sous GNOME, claire ou sombre
  comme le système (voir *Bureaux Linux*).
- **Gestionnaire de projets** : sans projet, la fenêtre prend une taille compacte (1160 × 820 à
  100 %) et montre la liste des projets de l'utilisateur, comme celui de Godot : étoile des
  favoris (toujours en tête), logo, nom en gras, dossier, date de dernière ouverture ; filtre,
  tri (dernière édition, nom, chemin) ; *Create* (nom, dossier parent, création du dossier,
  vérifications en direct ; le projet reçoit `assets/scenes/Main.dvxscene` et s'ouvre), *Import*
  (un `.dvxproj`, ouvert aussitôt), *Scan* (ajoute les projets d'un dossier et de ses
  sous-dossiers, sans entrer dans `.git`, `.devex`, `out`...), *Edit* (ou double-clic, Entrée),
  *Run* (lance `devex-player` à côté de l'éditeur, qui continue seul), *Rename*, *Show in
  Folder*, *Remove* (de la liste seulement), *Remove Missing*. Ouvrir un projet agrandit la
  fenêtre en éditeur dans le même processus ; *Project > Project Manager* ou Ctrl+Maj+Q y
  revient. La liste (`[project path favorite last_opened]`) remplace les projets récents, dont
  l'ancien format est relu. Un `.dvxproj` passé en argument s'ouvre directement. Les dialogues
  de fichiers sont ceux du système (SDL3), sans bloquer : la réponse arrive par
  `Platform::pollEvents`. C'est le **premier panneau écrit avec `Devex::Ui`** (voir *Une seule
  interface, deux usages*) : ses boutons ont des infobulles, chaque ligne a un menu contextuel (clic
  droit : Edit, Run, Show in Folder, favori, Remove), le tri est une liste déroulante, et Create,
  Rename et Remove sont des modales avec leur voile ; Échap les ferme, Entrée ouvre le projet
  choisi.
- **Onglets de scènes** (`src/tools/SceneTabs`) : chaque scène ouverte a son onglet au-dessus du
  viewport, avec son fichier, sa scène, son historique d'annulation, sa sélection et sa caméra.
  L'onglet actif vit là où le reste de l'éditeur le lit (la scène de l'application, les champs
  des outils) ; les autres attendent dans leur onglet, et changer d'onglet échange les deux
  sans copier. *New Scene* (ou *+*) ajoute une petite scène éclairée (soleil, ciel, caméra, sol,
  cube) ; *Open Scene…*, un double-clic sur une scène de *FileSystem* ou *Open Prefab* l'ouvre dans
  un onglet, ou montre le sien si elle est déjà ouverte ; une scène glissée dans le viewport y
  place une instance (voir *Préfabs*) ; une scène neuve intacte cède sa place. Les onglets modifiés portent un point ; fermer un onglet (croix,
  Ctrl+W) demande d'enregistrer ses modifications, quitter, changer de projet ou revenir au
  gestionnaire les demande pour toutes les scènes concernées (*Save*/*Save All*, *Don't Save*,
  *Cancel* ; une scène sans fichier montre son dialogue d'enregistrement puis l'action continue).
  Ctrl+Tab passe à l'onglet suivant ; en Play, les onglets sont figés sur la scène jouée. À
  l'ouverture d'un projet, l'éditeur rouvre les scènes laissées ouvertes et l'onglet actif
  (`.devex/editor.dvx`, format 2, une section `[scene]` par onglet avec sa caméra ; l'ancien
  `last_scene` est relu), sinon la première scène du projet, sinon une nouvelle ; une scène déjà
  remplie par l'application est gardée dans un onglet sans fichier. *Save All Scenes*
  (Ctrl+Alt+S) enregistre toutes les scènes qui ont un fichier. Les modifications non
  enregistrées sont repérées par l'identifiant d'état de chaque historique
  (`CommandHistory::stateId`). Le code du jeu rechargé libère et restaure aussi les composants
  des scènes en arrière-plan (`ToolsOverlay::forEachBackgroundScene`).
- **Viewport** : la scène est rendue à la taille du panneau. Caméra de l'éditeur indépendante des
  caméras de la scène : clic droit maintenu pour regarder et voler (ZQSD/WASD, A/E pour
  descendre et monter, Maj accélère, molette règle la vitesse), Alt + clic gauche pour tourner
  autour du pivot, clic milieu pour se déplacer, molette pour avancer, F pour cadrer la
  sélection.
- **Scène et jeu en Play** : le centre se partage, comme le font Unity et Godot avec leurs vues de
  scène et de jeu : à gauche, la scène par la caméra de l'éditeur, avec sa grille, ses icônes, la
  sélection et les gizmos, sur la copie jouée ; à droite, le jeu par sa caméra, dans une vue du
  renderer (`render::RenderView`), avec son interface ; une barre entre eux, qu'un glisser déplace.
  Les boutons de la barre d'outils rendent tout le centre à l'un ou à l'autre ; un menu donne au jeu
  la forme de la fenêtre du projet, 16:9, 16:10 ou 4:3, avec des bandes autour, ou toute la place de
  sa vue. Un clic sur le jeu lui donne le clavier et la souris, un clic sur la scène les rend à
  l'éditeur ; Play donne le clavier au jeu. Ce qu'on change sur la scène pendant le jeu (déplacer,
  régler dans l'inspecteur, supprimer) change la partie qui tourne, avec son propre historique, et
  disparaît au Stop comme la copie. La taille et le pointeur que l'interface du jeu lit sont ceux de
  sa vue (`ToolsOverlay::gamePixels`, `gamePointer`) ; quand le centre ne montre que la scène, le
  jeu tourne sans être dessiné, ni son interface. Les entités masquées par l'œil restent dessinées
  pendant le jeu, et l'écran de l'autre type ne vide plus la scène : la scène et le jeu tirent leurs
  maillages et leurs sprites des mêmes listes. Les miniatures des sauvegardes prennent l'image du jeu
  (`ToolsOverlay::gameView`). Le choix du partage, de la forme et de la visibilité des interfaces
  ne dure que la session ; les préférences de grille, d'icônes et de collisions sont enregistrées.
- **Sélection** : un clic choisit la lumière ou la caméra dont l'icône est sous la souris (sur
  le CPU), sinon demande au GPU l'objet visible sous le pixel ; les entités sélectionnées et leurs
  descendants sont entourés. Voir *Sélection et édition des entités*.
- **Gizmos** (maison, `src/tools/Gizmo`) : W déplacement (axes, plans, plan de la vue), E
  rotation (anneaux par axe, anneau de la vue), R échelle (axes, uniforme au centre) ; X alterne
  axes du monde et de l'entité (l'échelle est toujours locale). Taille constante à l'écran,
  poignées testées en pixels, poignée survolée ou active en jaune. Ctrl aimante par 0,5 m, 15°
  ou 0,1. Glisser modifie `Transform` en direct ; le relâchement enregistre une seule étape
  annulable, pour toutes les entités déplacées. Parent quelconque : le déplacement passe par
  l'inverse de sa matrice monde.
- **Icônes et repères** : grille au sol autour de la caméra, dont les subdivisions s'adaptent
  au zoom depuis l'unité choisie dans Editor Settings ; elle s'estompe au loin, avec couleurs et
  opacité réglables et axes colorés. Icônes des lumières et des
  caméras, portée des lumières ponctuelles, cône des spots et pyramide de la caméra quand elles
  sont sélectionnées.
- **Traits des outils** (jalon 91) : chaque segment est élargi en deux triangles à la largeur
  demandée en pixels, avec une couverture lissée, sans dépendre de `wideLines`. Le clipping est
  fait avant la division par W. Les outils restent après le resolve temporel, avec une projection
  sans jitter. Pour une grille au sol, la profondeur est évaluée dans son plan au même rayon que
  la scène jitterée ; un léger biais couvre la précision de rasterisation. Les coins élargis à
  l'horizon restent dans la plage de profondeur pour ne pas couper le trait selon l'échantillon.
  Les autres traits de scène gardent leur profondeur réelle. Tests sur captures d'une caméra
  immobile, largeur des traits et occultation ; `RenderWorld::lineWidth/sceneLineDepthPlane`,
  constantes de 80 octets, API des jeux 34.
- **Barre d'outils du viewport** : sélection seule (Q, sans gizmo), déplacement (W), rotation (E),
  échelle (R), axes locaux ou du monde, aimantation permanente (Ctrl l'inverse), grille, icônes
  des lumières et caméras, cadrage ; à droite, vitesse de vol, EV de la caméra de l'éditeur et
  aide des contrôles en infobulle. En Play, elle garde les outils de la scène quand elle est montrée,
  et ajoute à droite l'état du jeu, le partage du centre (côte à côte, scène, jeu) et la forme du jeu ;
  la scène est encadrée à la couleur d'accent, puisqu'on y change la partie qui tourne.
- **Création** : le *+* de *Scene* (sous l'entité choisie, comme chez Godot), *Edit > Create
  Entity…* et *Create Child…*, ou le menu contextuel de l'arbre ouvrent la fenêtre **Create
  Entity**, l'équivalent du *Create New Node* de Godot. Devex ayant des entités et des composants
  plutôt que des types de nœuds, elle propose **chaque composant** (du moteur et du code du jeu),
  qui crée une entité le portant avec ce qu'il lui faut (une place dans le monde, ou le rectangle,
  l'image et le texte d'un élément d'interface ; un soleil incliné, une caméra qui ne prend pas la
  place de celle du jeu), et les **préréglages** qui en réunissent plusieurs (Cube, Static box,
  Rigid box, Trigger zone, 2D camera…). L'entité se pose au pivot de la caméra, ou comme enfant. La
  même fenêtre sert à *Add Component* : elle n'offre alors que ce qui manque à l'une des entités
  choisies, ajoute avec le composant ce dont il a besoin, et propose *New Script*. Faite avec
  `Devex::Ui`, elle s'éloigne de l'arbre de Godot : une **palette** avec la recherche en haut (le
  clavier y va dès l'ouverture ; les noms qui commencent par ce qui est tapé d'abord, puis les mots
  des noms, le composant, la catégorie et la description, tous les mots devant se trouver), les
  catégories en colonne d'icônes à gauche avec *Favorites* et *Recent*, les résultats en lignes
  arrondies (icône teintée, nom, description, catégorie, étoile) et une fiche à droite (grande
  icône, type, catégorie, description, ce que l'entité reçoit). Haut, Bas, Page haut et bas
  choisissent, Entrée ou un double-clic crée, Échap ferme. Favoris et récents (les dix derniers)
  sont gardés **par projet**, comme chez Godot, dans `.devex/creation.dvx`. Le catalogue
  (`src/tools/CreationCatalog`) est du code pur, testé sans fenêtre. Un modèle glissé dans le
  viewport se pose au sol sous la souris ; un matériau glissé sur un objet le remplace. Suppr
  supprime la sélection. Ctrl+A garde son rôle de *tout sélectionner* (il ajoute un nœud chez
  Godot).
- **Raccourcis** : Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Maj+S, Ctrl+Alt+S, Ctrl+W, Ctrl+Tab ; F5 ou Ctrl+P
  pour jouer, F7 pause, F8 arrêt, F9 pas à pas ; Ctrl+B compile le code du jeu ; Ctrl+Maj+Q
  revient au gestionnaire de projets, Ctrl+Q quitte.
- **Pendant le jeu** : l'historique des modifications est mis de côté ; les modifications faites
  à la copie jouée ont leur propre historique, oublié à l'arrêt.
- **Au repos** (jalon 61) : comme le mode basse consommation de Godot, l'éditeur ne dessine que
  lorsque quelque chose change. Il dessine chaque image tant que quelque chose bouge ou que
  l'utilisateur agit, et une demi-seconde après. Ensuite, il attend un événement avant chaque image
  (`Platform::waitEvents`, sur `SDL_WaitEventTimeout`), et en dessine quand même une toutes les
  250 ms : pour le curseur du texte, les infobulles et le travail des autres fils (imports,
  compilation, sortie). Comptent comme activité :
  - un événement du système (souris, clavier, fenêtre), la réponse d'un dialogue de fichiers, ou
    `Platform::wake` depuis un autre fil ;
  - un bouton de la souris tenu, et la caméra qui vole, tourne ou glisse ;
  - un aperçu qui joue (panneau Animation, SpriteFrames, son), ou une sélection au clic qui attend
    la réponse du GPU ;
  - le mode Play, pause comprise ;
  - des particules vivantes, des tuiles animées à l'écran, des assets en chargement, une scène
    chargée en arrière-plan.

  `ToolsOverlay::isAnimating` donne ce qui bouge dans les outils, et les panneaux le signalent
  pendant leur mise à jour. *Editor Settings > Display > Update Continuously* (décoché par défaut,
  comme chez Godot ; `update_continuously` dans `[theme]`) dessine chaque image, pour mesurer. Les
  images qui suivent une attente ne comptent pas dans les FPS de la barre d'état ni dans la courbe
  des temps d'image : on y lit le rythme des images enchaînées, pas celui du repos. Rien ne
  l'indique à l'écran. Le jeu et le lecteur ne sont pas concernés. `pollEvents` lit les manettes
  lui-même (`SDL_UpdateJoysticks`, avec `SDL_HINT_AUTO_UPDATE_JOYSTICKS` à 0). Si SDL s'en
  chargeait, l'attente se réveillerait toutes les 3 ms dès qu'une manette est branchée : 23 ms de
  processeur par seconde pour rien. Mesures sur le projet d'exemple (scène 3D, Release, une
  manette branchée) : au repos, l'éditeur dessine 4 images par seconde et prend 17 à 20 ms de
  processeur par seconde et 6,5 % du GPU, contre 336 ms et 39 % en continu.

### Sélection et édition des entités

- **Sélection multiple** (`src/tools/Selection`) : la sélection est une liste d'UUID dans l'ordre
  où ils ont été choisis ; la dernière entité est l'**active**. Le gizmo s'y place, l'inspecteur y
  lit ses valeurs, et *Create Child* s'en sert. Chaque onglet de scène garde la sienne ; ce que
  l'annulation retire en sort.
- **Dans l'arbre** : un clic sélectionne, Ctrl+clic ajoute ou retire, Maj+clic prend les lignes
  entre la dernière cliquée et celle-ci, dans l'ordre affiché (Ctrl+Maj ajoute la plage) ; un clic
  sous les lignes ne choisit rien. Les flèches Haut et Bas changent d'entité, Gauche et Droite
  replient et déplient ; l'entité choisie dans la vue vient dans le champ de l'arbre. Glisser une
  ligne d'une sélection emporte la sélection entière, en une étape, sans passer sous elle-même ni
  sortir d'une instance de préfab. Comme chez Godot, **le quart haut d'une ligne place avant elle,
  le quart bas après, le milieu dedans** : un trait d'accent ou la ligne éclairée le montrent
  pendant le glisser ; sous les lignes, l'entité va en dernier parmi les racines. Un modèle ou un
  préfab venu de FileSystem va dans la ligne où il est lâché. L'ordre des frères est celui du
  fichier de scène : `makeReparentCommand` prend le frère devant lequel placer l'entité, et son
  annulation la remet exactement où elle était (`Scene::placeLast` la remet en dernier sans
  changer de parent, ce que `setParent` laisse en place).
- **Dans la vue** : Maj+clic ajoute, Ctrl+clic ajoute ou retire. Un glisser commencé hors d'une
  poignée trace un **rectangle** qui sélectionne ce qu'on voit : les objets dont des pixels sont
  visibles dedans, lus sur le GPU comme le clic, et les icônes des lumières et caméras qu'il
  contient ; pas ce que cachent les murs.
- **Préfabs** : une instance est un seul objet dans la vue. Le premier clic sélectionne son
  instance la plus extérieure, les suivants descendent d'instance en instance jusqu'à l'entité
  sous la souris, que les clics suivants gardent (comme Unity) ; un rectangle sélectionne
  l'instance la plus extérieure. L'arbre sélectionne toujours exactement la ligne cliquée.
- **Gizmo sur plusieurs entités** : il agit sur l'entité active et entraîne les autres racines de
  la sélection (celles qu'aucun ancêtre sélectionné ne porte), chacune autour de sa propre origine
  comme le mode *Pivot* de Unity : même déplacement dans le monde, même rotation dans le monde,
  même rapport d'échelle. Quand l'active est portée par un ancêtre sélectionné, seul l'ancêtre
  bouge. Une étape d'annulation pour le tout.
- **Inspecteur de plusieurs entités** : les composants qu'elles ont toutes. Chaque champ montre la
  valeur de l'active, ou un tiret quand les autres diffèrent (case indéterminée pour une case à
  cocher, tiret par composante pour un vecteur ou des angles) ; une modification va à toutes,
  un vecteur seulement dans les composantes changées, et devient une étape d'annulation. Les
  listes s'éditent entité par entité. *Add Component* ajoute aux entités qui ne l'ont pas ; retirer
  un composant le retire de toutes, sauf si l'une le tient de son préfab. Les couleurs montrent la
  valeur de l'active sans tiret.
- **Copier, couper, coller, dupliquer** (Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+D, et les menus) : la copie
  est un texte `[entities format=1]` suivi des arbres des racines de la sélection, tels que
  `saveEntityTree` les écrit (`scene::saveEntityTrees`), mis dans le **presse-papiers du
  système** : on colle dans une autre scène, un autre projet ou un autre éditeur ouvert, et on
  peut le lire. Coller donne à chaque entité un **UUID neuf** (`scene::copyEntityTrees`) : les
  références entre entités copiées suivent, celles vers d'autres entités restent, et les instances
  de préfab restent liées, avec les entités qu'on leur a ajoutées et les références vers leurs
  entités (UUID dérivés de la nouvelle instance). Les entités collées vont à côté de l'active,
  sous le même parent ; dupliquer place chaque copie juste après son original. Une copie qui
  prendrait le nom d'un frère est renommée : « Crate 3 » devient « Crate 4 », « Crate » devient
  « Crate 2 ». Chaque opération est une étape d'annulation et sélectionne ce qu'elle crée.
- **Renommer** : F2 ou le menu ; le nom s'édite dans l'arbre, Entrée ou un clic ailleurs valide,
  Échap annule.
- **Masquer dans la vue** (l'œil de fin de ligne, H, ou le menu) : comme la visibilité de scène de
  Unity, l'entité et ses descendants disparaissent de la vue de l'éditeur (maillages, icônes,
  formes de collision) et ne se sélectionnent plus au clic ; le jeu, lui, les voit toujours, et
  le Play les montre. La liste est gardée par onglet et dans `.devex/editor.dvx` du projet
  (`hidden` de la section de la scène), écrite dès qu'elle change ; elle se perd quand l'onglet
  de la scène est fermé, comme sa caméra. *Show All in Viewport* les rend toutes.
- **Glisser un matériau** du FileSystem sur un objet de la vue : l'objet sous la souris est
  entouré pendant le glisser (une sélection GPU par frame), et le lâcher remplace le premier champ
  matériau de ses composants (celui de `MeshRenderer`), en une étape ; sur une instance de
  préfab, c'est une modification de l'instance.
- **Raccourcis** : Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+D, Ctrl+A (tout sélectionner), F2, H et Suppr
  agissent quand l'arbre ou la vue a le clavier, jamais pendant la saisie d'un texte ni, pour la
  vue, pendant le jeu ; Ctrl tenu désactive les touches d'outils de la vue (Ctrl+X coupe, il ne
  change pas d'axes).

### Assets

- **Projet** : `ApplicationConfig::project` désigne le `.dvxproj` (ou l'éditeur l'ouvre) ; `Runtime` ouvre alors une
  `AssetDatabase` sur son dossier `assets/`. Le bac à sable est le projet `samples/sandbox`,
  ouvert depuis les sources pour que les modifications d'assets s'y voient en direct.
- **Sources et importeurs** : chaque fichier dont l'extension a un importeur est une source ;
  `texture` (`.png`, `.jpg`, `.tga`, `.bmp`, `.hdr`, décodés par stb_image), `material`
  (`.dvxmat`), `gltf` (`.gltf`, `.glb`), `fbx` (`.fbx`), `obj` (`.obj`), `scene` (`.dvxscene`),
  `curve` (`.dvxcurve`), `frames` (`.dvxframes`), `animations` (`.dvxanims`), `tileset` (`.dvxtileset`), `animator`
  (`.dvxanimator`), `navmesh` (`.dvxnavmesh`), `shader` (`.dvxshader`) et `shader_graph`
  (`.dvxshadergraph`), entre autres. Les fichiers et dossiers cachés (`.`) sont ignorés.
- **`.dvxmeta`** : créé au premier scan avec un UUID aléatoire et les options par défaut de
  l'importeur. Il porte l'identité de l'asset : il se versionne avec la source. Un `.dvxmeta`
  illisible est signalé et laissé tel quel, jamais remplacé. Une source copiée avec son
  `.dvxmeta` (UUID déjà vu) reçoit de nouveaux identifiants.
- **Sous-assets** : les éléments d'un fichier (maillages, matériaux, textures d'un modèle) sont
  listés dans le `.dvxmeta` par type, **clé** et UUID. La clé est le nom du fichier, un nom de
  repli (`Mesh 2`) ou le nom suivi de `#index` en cas de doublon ; une texture reçoit le suffixe de
  son rôle (` (linear)`, ` (normal)`, ` (metallic-roughness)` pour celles que l'import FBX
  assemble). Une clé connue garde son UUID ; une clé disparue reste listée,
  pour que son UUID revienne avec elle.
- **Cache** : chaque import écrit ses artefacts (`imported/<uuid>.dvxasset`, écriture atomique)
  et un enregistrement texte (`sources/<uuid>.dvxsource`) : importeur et version, empreinte des
  options, taille, date et hachage XXH64 de la source et de ses dépendances, artefacts produits,
  erreur éventuelle. À l'ouverture, ces enregistrements rendent les assets disponibles
  immédiatement ; les artefacts qu'aucun enregistrement ne cite sont supprimés.
- **Détection des changements** : taille et date d'abord, contenu haché seulement si elles
  diffèrent (un fichier touché sans changement n'est pas réimporté). Changent aussi l'import :
  options, importeur, version, dépendances (buffers et images externes d'un `.gltf`, images d'un
  FBX, `.mtl` et images d'un OBJ), artefact manquant. Une source déplacée avec son `.dvxmeta` garde ses assets sans réimport.
- **Imports** : sur le `core::JobSystem` (un thread par cœur moins un), en parallèle entre fichiers
  et à l'intérieur (lignes de blocs d'une texture, textures d'un glTF). `AssetDatabase::update`,
  appelé au début de chaque frame, applique les imports terminés et renvoie des `AssetEvent`
  (`Imported`, `Removed`). Un import échoué garde les assets de l'import réussi précédent et
  n'est retenté qu'après un changement ; `reimport` force un import.
- **Surveillance** : efsw observe `assets/` ; après 250 ms sans événement, un scan complet
  (dates seulement) décide des réimports. Les éditeurs qui enregistrent en plusieurs étapes ne
  provoquent donc qu'un import.
- **Suppression** : les assets d'une source supprimée disparaissent (`Removed`) avec leurs
  artefacts ; son `.dvxmeta` reste, et la source qui revient retrouve ses UUID.
- **Déplacement** (`AssetDatabase::movePath`, jalon 58) : un fichier ou un dossier de `assets/` ou
  de `code/` change de nom ou de dossier dans sa racine, avec le `.dvxmeta` d'une source : ses UUID
  et son import restent, les scènes qui le citent par UUID n'ont rien à changer. Les chemins
  `res://` du projet qui y menaient suivent (scène de démarrage, scènes et dossiers d'export). Le
  nom passe par la validation des nouveaux fichiers (`Project::newFilePath`) ; un nom pris est
  refusé, sauf une autre casse du même nom, un dossier ne va pas dans lui-même, et un `.dvxmeta`
  qui ne suit pas ramène la source. Les chaînes `res://` écrites dans le code ne changent pas,
  comme dans Godot.
- **Chargement** : l'`AssetManager` de `Runtime` charge un asset la première fois qu'il sert
  (maillage et matériaux d'un `MeshRenderer`, textures d'un matériau, modèle placé). Avec le
  pool de jobs de l'application, les **maillages et textures se chargent en arrière-plan** :
  les demander lance la lecture et le décodage sur un worker et ne renvoie rien ; une fois par
  frame, avant l'extraction de la scène, `finishLoads` confie ce qui est fini au renderer
  (64 Mo au plus par frame : la copie dans la mémoire de staging se fait sur le thread
  principal), qui les copie sur le GPU. En attendant, les maillages ne sont pas dessinés et les
  matériaux prennent les textures par défaut : rien ne gèle, les objets apparaissent en quelques
  frames. Les matériaux, modèles, polices (dont l'atlas suit le même chemin vers le GPU),
  triangles des colliders, sons, animations, thèmes et textes des scènes restent lus quand on
  les demande : légers, ou nécessaires tout de suite. Sans pool de jobs (tests, outils), tout se
  charge quand on le demande, comme avant.
- **Sûreté des workers** : un worker ne touche qu'une fonction de lecture préparée sur le thread
  principal (`AssetSource::artifactReader` : le chemin de l'artefact pour la base d'assets, dont
  la liste change pendant les imports ; l'appel direct pour un paquet, immuable) et une file
  partagée qu'il garde en vie. Chaque demande a un numéro : un réimport en lance une nouvelle et
  rend l'ancienne périmée. Changer de source ou détruire le gestionnaire incrémente une
  génération, attend les lectures en cours et oublie les autres, qui s'arrêtent sans rien lire.
- **Rechargement** : sur `Imported`, un maillage ou une texture chargé est relu en arrière-plan et
  **reste affiché jusqu'à ce que la nouvelle version soit prête**, qui prend alors un nouveau
  handle (l'ancien est libéré après les frames en vol) ; un matériau garde le sien, et les
  matériaux sont résolus à nouveau quand des textures arrivent. Les maillages enregistrés par
  l'application (primitives) ne sont jamais détruits par lui.
- **Préchargement** : `AssetManager::preload` lance le chargement d'un asset sans l'utiliser,
  `isReady` dit s'il est chargé et, pour ce qui se dessine, copié sur le GPU (un matériau l'est
  quand ses textures le sont ; un asset qui a échoué compte comme prêt, pour ne pas attendre
  indéfiniment), `pendingLoads` compte ce qui est en route. L'éditeur l'affiche dans sa barre
  d'état (*Loading N assets*) et le panneau *Statistics* montre les copies vers le GPU ; le
  profileur montre les zones *Load a mesh* et *Load a texture* sur les workers, *Finish loads*
  et *Uploads* sur le thread principal, et la passe *Uploads* du GPU.
- **Scènes chargées en arrière-plan** : `SystemContext::sceneToLoadInBackground` (ou
  `Application::loadSceneInBackground`, `Game.LoadSceneInBackground` en C#) lit et construit la
  scène tout de suite, hors de l'écran, puis précharge les assets que nomment les champs de ses
  composants (`scene::referencedAssets`, par la réflexion, listes comprises). La scène courante
  continue ; `SystemContext::loadingScene` et `loadingProgress` (`Game.IsLoadingScene`,
  `Game.LoadingProgress`) donnent la part prête, de 0 à 1, pour un écran de chargement ; quand
  tout est prêt, elle remplace la scène courante comme `sceneToLoad`, qui reste le chemin
  immédiat et annule un chargement en cours. En C#, `Assets.Preload` et `Assets.IsReady`. La
  version de l'API des jeux passe à 10, celle de l'amorce C# à 7. Tab, dans le bac à sable,
  change de scène ainsi.
- **Textures** : mipmaps complets calculés en espace linéaire pour les couleurs sRGB, normales
  renormalisées à chaque niveau. Les images Radiance `.hdr` deviennent des textures `RGBA16F`
  non compressées, pour les ciels. Compression **BC7** (sRGB pour les couleurs, perceptuelle) par
  l'encodeur bc7e de basisu, **BC5** pour les normal maps ; options `srgb`, `normal_map`,
  `mipmaps`, `compress` et `quality` (`fast`, `normal`, `high`). Un glTF déduit le rôle de chaque
  image de son usage : couleur de base et émission en sRGB, métal-rugosité et occlusion en
  linéaire, normales en BC5.
- **glTF** : l'asset principal est un **modèle** (nœuds de la scène par défaut avec transformations
  locales). Les primitives d'un maillage deviennent ses sous-maillages, chacun avec son matériau,
  et gardent les tangentes du fichier ou reçoivent des tangentes MikkTSpace ;
  les matériaux reprennent tous les paramètres PBR (y compris `KHR_materials_emissive_strength`).
  Les images référencées par un `.gltf` sont importées comme sous-assets du modèle, même si elles
  sont aussi des textures du projet.
- **FBX et OBJ** : lus par **ufbx** (v0.23.1, un seul fichier C vendu dans `third_party/ufbx`,
  compilé en bibliothèque statique avec ses propres avertissements), ils donnent les mêmes assets
  qu'un glTF : un modèle, un maillage par géométrie (un sous-maillage par matériau, faces
  triangulées, sommets identiques fusionnés, tangentes MikkTSpace), matériaux, textures,
  squelettes, skinning (les quatre os les plus lourds) et un clip par pile d'animation. Les
  deux formats partagent l'importeur ; l'OBJ n'a pas d'animation.
  - **Repère** : ufbx convertit les axes et l'unité du fichier au repère du moteur (Y-up, main
    droite, mètres), dans la géométrie et les translations, pas dans une échelle des nœuds ; les
    transformations propres aux maillages (*geometric transforms*) sont appliquées aux sommets et
    les modes d'héritage d'échelle compensés. Un OBJ, qui ne dit rien, est pris en mètres et Y-up.
  - **Échelle** : l'option `scale` du `.dvxmeta` (1 par défaut) multiplie le tout. L'échelle
    uniforme et fixe des nœuds racines est **cuite** dans les maillages et les translations de
    leurs descendants (ce qui commute avec leurs rotations), avec la pose de référence des skins
    corrigée : les objets qu'exporte Blender, à l'échelle 100 pour compenser le centimètre de
    ses fichiers, arrivent à l'échelle 1 comme ceux d'un glTF. Une racine dont l'échelle est
    animée, non uniforme, ou dont un maillage est partagé avec une racine d'une autre échelle, la
    garde.
  - **Matériaux** : ufbx ramène chaque modèle d'ombrage (Lambert, Phong, Standard Surface,
    Physical de 3ds Max, matériaux de Blender relus en PBR…) à des paramètres PBR. Une texture
    remplace la couleur à laquelle elle est reliée ; les couleurs sont prises linéaires, comme
    Blender les écrit. Rugosité et métal, dans des cartes séparées en FBX, sont **assemblés**
    dans une texture métal-rugosité (vert et bleu), une carte de brillance inversée ; une même
    image pour les deux est prise comme déjà assemblée. L'opacité d'un matériau Phong vient de
    sa transparence ; une opacité reliée à l'image de couleur donne un matériau découpé (`Mask`),
    une opacité fixe inférieure à 1 un matériau transparent.
  - **Images** : intégrées au FBX, ou cherchées au chemin relatif écrit dans le fichier puis sous
    leur seul nom à côté du modèle ; les chemins absolus (souvent ceux de la machine de
    l'artiste) ne sont pas suivis. Une image introuvable est signalée et le matériau garde ses
    valeurs.
  - **Animations** : chaque pile est échantillonnée par ufbx en clés linéaires (30 par seconde
    pour les courbes non linéaires, clés réduites quand elles s'alignent) à partir de zéro ; les
    pistes constantes égales à la pose de repos sont omises.
  - Non importés : caméras, lumières, morph targets, matériaux propres à une instance d'un
    maillage partagé.
- **Ajout de fichiers** : `AssetDatabase::addFile` copie un fichier extérieur dans un dossier du
  projet, avec les fichiers qu'il lit (`Importer::findDependencies` : buffers et images d'un
  `.gltf`, images d'un FBX, `.mtl` et images d'un OBJ), écrit son `.dvxmeta` et renvoie l'UUID du
  modèle à venir. L'éditeur l'utilise pour les fichiers déposés sur la fenêtre.
- **Inspecteur des modèles** : cliquer un modèle dans FileSystem montre ce que son fichier a donné
  (maillages, matériaux, textures, animations), **Place in Scene**, **Reimport** et ses réglages
  d'import : échelle (FBX et OBJ), compression et qualité des textures ; changer un réglage
  réimporte le fichier. Les modèles déjà placés gardent la position de leurs nœuds (ce sont des
  copies) : seuls leurs maillages suivent.
- **Outils** : panneau *Assets* (sources, type, statut, erreur en infobulle, réimport, sous-assets
  dépliables) ; un asset se glisse sur un champ `AssetId` de l'inspecteur, un modèle dans la
  hiérarchie (placement annulable). L'inspecteur liste les assets du type attendu.

### Préfabs

- **Modèle** : comme Godot, un préfab est une **scène** ordinaire (`.dvxscene`), placée dans d'autres
  scènes où elle reste liée à son fichier. Les préfabs s'imbriquent à tous les niveaux : un préfab
  contient des instances d'autres préfabs, avec leurs propres modifications. Pas de type d'asset à
  part : toute scène peut servir de préfab (le bac à sable les range dans `assets/prefabs`).
- **Fichier** : une instance est une section d'entité qui nomme son préfab, suivie de ses
  modifications :

  ```text
  [entity uuid="2c1f5e0a-7d4b-4c9e-8f3a-6b5d2e1c0f47" name="Lamp zone"]
  parent = "b41e7c02-9d3a-4f6e-8c11-5a2e9b7d0f44"
  prefab = asset("9a3e4f21-5c6d-4b7a-8e9f-0a1b2c3d4e5f")

  [override type="Transform"]
  position = vec3(-8, 3.2, -6)

  [override target="7e2d9c4b-1a3f-4e5d-9b8c-2f6a0d1e3c57" type="PointLight"]
  color = vec3(0.55, 0.75, 1)

  [override target="7e2d9c4b-1a3f-4e5d-9b8c-2f6a0d1e3c57" name="Bulb"]
  ```

  `target` est l'UUID d'une entité dans le préfab (la racine quand il manque) ; `type` change des
  champs d'un composant, ou **ajoute** le composant avec ces champs si l'entité du préfab ne l'a
  pas ; `name` renomme. Les entités ajoutées sous celles de l'instance sont des sections
  ordinaires dont le parent est un UUID dérivé. Seules les **différences** sont écrites : un
  champ changé dans le préfab atteint toutes les instances qui ne l'ont pas modifié. Retirer un
  composant ou une entité du préfab dans une instance n'est pas possible (il faut *Make Local*).
- **UUID** : les entités d'une instance ont des UUID **dérivés** de celui de l'instance et du leur
  dans le préfab (`derivePrefabUuid`, un hachage 128 bits marqué version 8, jamais produit par
  `Uuid::generate`). Ils sont stables d'un chargement à l'autre : sélection, annulation et
  entités ajoutées y font référence. Un préfab à une seule racine donne sa racine à l'entité de
  l'instance ; avec plusieurs racines, l'entité de l'instance les regroupe (avec un `Transform`).
- **Chargement** : les sections deviennent une liste plate d'entités (`FlatScene`) où chaque
  instance est remplacée par les entités de son préfab, chargées récursivement, auxquelles les
  modifications s'appliquent au niveau du texte ; les entités sont ensuite créées d'un coup.
  Les entités d'une instance reçoivent `PrefabEntity` (la racine de l'instance extérieure qui les
  enregistre, et leur UUID dans le préfab), les racines d'instances (imbriquées comprises)
  `PrefabInstance`. Ces composants ne sont jamais écrits comme les autres.
- **Enregistrement** : l'instance est comparée à sa **base**, le préfab chargé seul avec les mêmes
  UUID (`prefabBase`, mise en cache), champ par champ sur les valeurs écrites par la réflexion,
  pour que les flottants se comparent à l'identique. Les entités ajoutées sont écrites après les
  modifications. Copier une entité intérieure à une instance l'écrit en entités ordinaires.
- **Sources des préfabs** : `setPrefabSourceLoader` donne au module le moyen de lire une scène par
  `AssetId`, pour tout le processus ; le runtime passe par `AssetManager::sceneText` (fichier
  source, sinon artefact importé), qui garde le texte jusqu'à l'événement d'import suivant. Les
  préfabs lus sont gardés, avec leurs dépendances, et relus quand leur texte ou celui d'un préfab
  qu'ils contiennent change.
- **Robustesse** : un préfab absent ou illisible laisse l'instance **non résolue** : une entité
  vide qui garde ses sections `override` telles quelles et les réécrit (avertissement). Un préfab
  qui se contient lui-même, directement ou non, est détecté (pile de chargement) et son instance
  intérieure reste non résolue. Une modification dont la cible a quitté le préfab est abandonnée
  (information) ; une entité ajoutée dont le parent a disparu passe sous l'instance. L'import d'une
  scène vérifie sa syntaxe sans charger ses préfabs (`PrefabLoading::KeepUnresolved`), les imports
  tournant hors du thread principal.
- **Mise à jour en direct** : quand un import change des scènes, l'éditeur enregistre, dans la scène
  éditée et celles des onglets en arrière-plan, les instances qui les utilisent (directement ou
  par un préfab intermédiaire) **avec les anciens textes** encore dans l'`AssetManager`
  (`snapshotPrefabInstances`), oublie ces textes, puis recharge les instances à leur place
  (`rebuildPrefabInstances`) : les modifications sont conservées, la scène n'est pas marquée
  modifiée. Une instance que le nouveau préfab ne permet plus de charger reste telle quelle, avec
  une erreur. Le jeu en cours (Play, `devex-player`) garde ses instances.
- **Code du jeu** : `scene::instantiatePrefab(scene, prefab, parent)` crée une instance avec un
  nouvel UUID ; un champ `AssetId` avec `.assetType = "scene"` choisit le préfab dans
  l'inspecteur.
- **Éditeur** :
  - une scène glissée depuis *FileSystem* dans le viewport (au sol sous la souris) ou sur l'arbre
    (comme enfant) crée une instance, en une étape annulable ; une scène ne peut pas se contenir
    elle-même. Le double-clic ouvre toujours la scène dans un onglet ;
  - l'arbre montre les racines d'instances avec l'icône de paquet et les entités venues de préfabs
    en bleu (en rouge si le préfab manque) ; ces entités ne se suppriment ni ne se déplacent
    (les commandes le refusent aussi), mais acceptent des enfants et des composants ;
  - le menu contextuel donne *Open Prefab*, *Make Local* et *Save as Prefab…* ; l'inspecteur,
    une ligne « Instance of » avec *Open*, *Revert All* et *Make Local* ;
  - les valeurs qui diffèrent du préfab ont une barre à la couleur d'accent et un nom en gras ; un
    clic droit propose *Revert to Prefab Value* (ou *Revert to Prefab Name*). Un composant ajouté
    est marqué ; les composants venus du préfab ne se retirent pas ;
  - *Revert All* retire toutes les modifications sauf la place de la racine (`Transform`, nom) et
    garde les entités ajoutées ; *Make Local* transforme l'instance, préfabs imbriqués compris, en
    entités ordinaires ;
  - *Save as Prefab…* écrit l'entité et ses descendants dans un **nouveau** fichier (dans
    `assets/prefabs` par défaut), racine ramenée à l'origine, puis remplace l'entité par une
    instance au même endroit, qui garde son UUID ; les deux étapes de la scène s'annulent en une
    (`makeReplaceEntityTreeCommand`), le fichier reste. Écraser un préfab existant est refusé.

### Physique

- **Moteur** : Jolt Physics 5.7 (MIT, le moteur physique de Godot 4), en DLL par vcpkg (`joltphysics`),
  derrière le module `Physics` : son API publique (`devex/physics/PhysicsWorld.hpp`) ne montre aucun
  type de Jolt, que les jeux n'ont pas besoin d'inclure. Jolt est initialisé tant qu'un monde existe
  (allocateur, fabrique, types), et `VerifyJoltVersionID` refuse une DLL compilée avec d'autres
  réglages.
- **Composants** (module `Scene`, sauvegardés et édités comme les autres) : `RigidBody` (type
  `static`, `kinematic` ou `dynamic`, masse en kg, frottement, rebond, amortissements, échelle de
  gravité, couche, rotations verrouillées, collision continue, vitesses) ; `BoxCollider`,
  `SphereCollider`, `CapsuleCollider`, `CylinderCollider` (taille et centre dans l'espace de leur
  entité, dont ils suivent l'échelle, drapeau `trigger`) ; `MeshCollider` (un maillage, celui du
  `MeshRenderer` par défaut ; triangles pour le décor, enveloppe convexe pour ce qui bouge) ;
  `CharacterController` (rayon, hauteur, pente et marche maximales, masse, force de poussée,
  couche ; `velocity`, `grounded` et `groundNormal` sont l'état du jeu, non sauvegardé).
- **Corps** : une entité avec `RigidBody` forme un corps avec ses colliders et ceux de ses
  descendants qui n'ont pas de `RigidBody` à eux (forme composée statique de Jolt) ; des colliders
  sans `RigidBody` au-dessus d'eux forment un corps statique. Les colliders `trigger` forment un
  capteur à part qui suit le corps (cinématique s'il bouge) et remarque aussi les corps
  cinématiques et les personnages. Un `RigidBody` dynamique avec un maillage non convexe prend son
  enveloppe convexe (avertissement). Le corps est placé à la position et à la rotation du monde de
  son entité ; les échelles sont intégrées aux formes (enveloppes et triangles mis à l'échelle,
  primitives redimensionnées, la plus grande échelle pour les sphères).
- **Synchronisation** : à chaque pas, le monde décrit les corps attendus par la scène et les
  compare à ceux qu'il a, par une signature des réglages et des formes : un corps apparaît avec ses
  composants, est reconstruit quand ils changent et disparaît avec eux ou avec son entité. Un corps
  dynamique ou statique dont l'entité a été déplacée par le jeu est téléporté ; un corps cinématique
  suit son entité (`MoveKinematic`) ; une vitesse modifiée dans `RigidBody` est appliquée. Après le
  pas, les corps dynamiques écrivent leur `Transform` (relative au parent), leur transformée du
  monde et leurs vitesses. Le coût est linéaire en nombre de corps ; des milliers de corps
  demanderont des marqueurs de modification plutôt que des signatures. La signature compte la
  place des formes au dixième de millimètre (et une rotation `q` comme `-q`), et range les formes
  d'un corps par entité : sans cela, l'arrondi des matrices du monde d'un corps qui tourne
  changeait à chaque pas et le reconstruisait (jusqu'au jalon 15).
- **Personnages** : un `CharacterVirtual` de Jolt par `CharacterController`, une capsule posée sur
  la position de l'entité, avec un corps intérieur pour être touché par les requêtes, les
  déclencheurs et les corps. À chaque pas, le jeu a mis sa vitesse ; debout, la vitesse verticale
  est remplacée par celle du sol (plateformes mobiles), sinon la gravité s'ajoute ; `ExtendedUpdate`
  marche sur les pentes, monte les marches (`step_height`) et colle au sol. La vitesse écrite en
  retour est relative au sol. Les personnages se bloquent entre eux.
- **Couches** : 16 couches nommées dans les réglages du projet, avec une matrice symétrique de qui
  touche qui (`[physics]` et `[physics_layer]` du `.dvxproj`, écrits seulement s'ils diffèrent des
  valeurs par défaut). Pour Jolt, une couche d'objet combine la couche du projet et le fait de bouger :
  deux corps statiques ne sont jamais testés, et la phase large n'a que deux couches (statique,
  mobile). *Project > Project Settings* nomme les couches, règle la gravité et la matrice ; les
  changements valent au prochain lancement du jeu.
- **Boucle** : le runtime crée un monde quand le jeu commence (démarrage hors de l'éditeur, Play dans
  l'éditeur, avec les réglages du projet) et le détruit à la fin (`ApplicationConfig::enablePhysics`).
  Chaque pas fixe : `onFixedUpdate`, systèmes `FixedUpdate`, transformées, pas de physique. Avant le
  rendu, les corps dynamiques, les personnages et leurs descendants sont placés entre leurs deux
  derniers pas selon l'avancement vers le prochain (transformées du monde seulement), pour un
  mouvement fluide à plus de 60 images par seconde. Les caméras lisent ces poses dans `LateUpdate` ;
  leurs changements locaux sont propagés avant le rendu en conservant l'interpolation des parents.
  Au début de chaque frame de gameplay, les transformées du monde retrouvent les poses simulées,
  même sans pas fixe, pour ne pas laisser la pose affichée contaminer `Update` ou `FixedUpdate`.
  Les maillages des colliders viennent de
  `AssetManager::meshData` (données du CPU, maillages intégrés compris).
- **Jeu** : `SystemContext::physics` (nul sans physique) donne `raycast`, `sphereCast` et
  `overlapSphere` (masque de couches, entité ignorée), `addForce`, `addTorque`, `addImpulse` et
  `addImpulseAt`, et les **contacts** (`Begin`, `End`, entités, déclencheur ou non) des pas de la
  frame, que les systèmes `Update` voient une fois. Un contact est compté par paire de corps, pas
  par paire de sous-formes. La version de l'API des jeux passe à 2.
- **Éditeur** : les formes des colliders et des personnages sont dessinées en fil de fer, vertes
  (bleues pour les déclencheurs) : celles de la sélection et de ses descendants, ou toutes avec le
  bouton de la barre d'outils du viewport ; les maillages ne sont pas dessinés. La simulation ne
  tourne qu'en Play. Le menu de création ajoute boîte statique, boîte et sphère rigides, personnage
  et zone de déclenchement ; l'inspecteur choisit la couche par son nom.
- **Réglages de Jolt** : pool de threads de Jolt (jusqu'à 8), 65 536 corps, 65 536 paires, 16 384
  contraintes de contact, 32 Mo de mémoire temporaire. Les corps au repos s'enfoncent de 2 cm au
  plus (tolérance de pénétration de Jolt). Les vitesses données à Jolt restent juste sous ses
  limites (500 m/s, 15π rad/s), que les vitesses relues, une fois arrondies, pouvaient dépasser.
  En Debug, une vérification de Jolt qui échoue est écrite en erreur fatale avant l'arrêt.

### Audio

- **Backend** : module `Devex::Audio`, basé sur **miniaudio**, avec `stb_vorbis` pour Ogg Vorbis.
  Un `AudioEngine` par application possède la sortie et les groupes de mixage ; un `AudioWorld`
  gère les sons de la scène jouée. Les types de miniaudio restent privés au module. Sans sortie
  sonore, le moteur continue avec un avertissement et un mélangeur sans périphérique, également
  utilisé par les tests pour lire les échantillons sans matériel audio.
- **Clips** : WAV, FLAC, MP3 et Ogg Vorbis sont importés comme assets `AudioClip` (`audio` dans la
  réflexion). L'artefact `.dvxasset` conserve le fichier encodé, sa fréquence, ses canaux, sa durée
  et les crêtes de sa forme d'onde. L'option d'import `loading` choisit `decoded` (PCM décodé une
  fois au chargement et partagé entre les lectures), `streamed` (décodage pendant chaque lecture)
  ou `auto` (décodé jusqu'à 10 secondes, sinon streamé). **Le fichier encodé reste en mémoire dans
  les deux cas** : il ne s'agit pas encore de streaming depuis le disque. Les références de clips
  suivent la même chaîne d'assets que les autres données, jusqu'au paquet exporté.
- **Sources** : `AudioSource` porte le clip, le volume, le pitch, la boucle, le démarrage
  automatique, le groupe et les réglages spatiaux. Une source 2D conserve le même volume partout ;
  une source spatialisée suit la position mondiale de son entité, avec atténuation inverse,
  linéaire, exponentielle ou désactivée, distances minimale et maximale, rolloff et Doppler.
  `playOnStart` démarre la source quand elle apparaît dans la scène jouée ; retirer la source ou
  l'entité arrête le son.
- **Écouteur** : le premier `AudioListener` disposant d'une transformation écoute ; à défaut,
  c'est la caméra marquée `primary`. Position et orientation suivent les transformations
  mondiales (Y-up, -Z avant) ; les vitesses des sources et de l'écouteur sont calculées chaque
  frame pour le Doppler. Un seul écouteur est actif.
- **Jeu** : `SystemContext::audio` et `Application::audio()` donnent l'`AudioWorld` (nul si
  l'audio est désactivé). `play(scene, entity)` recommence la source ; `stop`, `pause`, `resume`
  et `isPlaying` la pilotent ; `playOneShot(clip, position, volume, group, spatial)` joue un son
  ponctuel sans créer d'entité. En C#, `Audio.Play`, `Stop`, `Pause`, `Resume` et `IsPlaying`
  pilotent les mêmes sources ; `Audio.PlayOneShot(clip, position)` spatialise le son, tandis que
  la surcharge sans position le joue en 2D. `AudioSource` et `AudioListener` ont leurs vues C#
  générées comme les autres composants du moteur.
- **Groupes** : le `.dvxproj` enregistre le volume Master et huit groupes, dont Effects, Music et
  Voice par défaut, dans `[audio]` et `[audio_group]`. Les sources et sons ponctuels choisissent
  leur groupe par indice ; l'inspecteur l'affiche par nom (`audioGroup` en réflexion C++,
  `[AudioGroup]` sur un champ `uint` C#). Le C++ obtient l'indice avec
  `context.audio->engine().findGroup("Music")` puis appelle `setGroupVolume` ; le C# utilise
  `Audio.GetGroupVolume("Music")` et `Audio.SetGroupVolume("Music", 0.5f)`, ou `Audio.Master` pour
  le volume général. Ces changements du code ne réécrivent pas le projet.
- **Éditeur** : sélectionner un clip dans FileSystem affiche sa forme d'onde, ses informations,
  les boutons Play/Stop et le choix du mode de chargement (réimporté à chaque changement) ; un
  double-clic lance l'aperçu sonore, disponible hors Play. *Project > Project Settings* règle les
  volumes et noms des groupes. Le viewport dessine les icônes des sources et écouteurs, ainsi que
  les distances minimale et maximale de la source spatialisée sélectionnée. Les sons du jeu
  suivent la pause de Play et sont libérés à l'arrêt ou au changement de scène.
- **Bac à sable** : le lanceur C++ joue `throw.wav` à chaque balle, les cibles C# `hit.wav` à chaque
  impact et la porte C# sa source `door.wav` quand elle s'ouvre ou se ferme. Le cube flottant
  bourdonne avec une source spatialisée en boucle ; une ambiance Ogg en 2D tourne dans Music.
  Les sons sont synthétisés par `scripts/generate_sample_assets.py --audio-only` (encodage Ogg,
  MP3 et FLAC par `ffmpeg`), avec des clips de test dans les quatre formats.

### Animation squelettique

- **Import** : un fichier glTF ou FBX rigué produit, à côté de ses maillages et matériaux, un squelette et
  un asset `AnimationClip` par animation (`animation` dans la réflexion). Le maillage emporte les
  joints et poids de ses sommets (quatre par sommet, normalisés à l'import) et sa **pose de
  référence** (`inverseBind`) ; le modèle emporte la liste des joints de chaque skin et les clips du
  fichier. Les tangentes MikkTSpace, qui peuvent dédoubler des sommets, recopient le skinning.
- **Squelette** : instancier un modèle crée **une entité par os**, avec sa `Transform`, sous la
  racine du modèle ; le maillage skinné reçoit un `SkinnedMeshRenderer` dont la liste `bones` pointe
  ces entités dans l'ordre des joints. Les os sont donc visibles dans l'arbre, déplaçables, et on
  peut attacher un objet à une main en le mettant enfant de l'os.
- **Clips** : un clip décrit ses joints **par nom** et, pour chacun, des pistes de translation, de
  rotation ou d'échelle (interpolation `linear`, `step` ou `cubic spline`, comme glTF). Un clip joue
  donc sur n'importe quel squelette dont les os portent les mêmes noms ; un os absent est ignoré.
  Les morph targets ne sont pas importés.
- **Lecture** : le composant `Animator` porte le clip courant, la vitesse, la boucle, le démarrage
  automatique, la durée de fondu et le root motion. L'`AnimationWorld` avance les animateurs juste
  avant le calcul des transformations du monde, échantillonne le clip, **fond** avec le clip
  précédent pendant `blend_time` et écrit les transformations locales des os. Changer `clip` depuis
  l'inspecteur ou depuis le code lance le nouveau clip avec un fondu.
- **Root motion** : par défaut les clips animent sur place et le code déplace l'entité. Avec
  *Apply root motion*, le déplacement de l'os racine est retiré de la pose et donné à l'entité : à
  sa `Transform`, ou à la vitesse horizontale de son `CharacterController` quand elle en a un. Le
  retour au début d'une boucle n'est pas compté comme un déplacement.
- **Jeu** : `SystemContext::animation` et `Application::animation()` donnent l'`AnimationWorld` :
  `play(scene, entity, clip, fondu)`, `stop`, `pause`, `resume`, `isPlaying`, `time` et `setTime`.
  En C#, la classe `Animation` expose les mêmes appels, et `[AssetType("animation")]` limite un
  champ `AssetId` aux clips.
- **LOD d'animation** (jalon 90) : optionnel dans `Animator`, désactivé avec `lod_distance=0`.
  Au-delà de cette distance, les poses sont échantillonnées à `lod_frame_rate` (15 Hz par défaut),
  puis à `lod_far_frame_rate` (5 Hz) après `lod_far_distance` (60 m). Le spectateur le plus proche
  décide ; hystérésis des distances et ticks déphasés entre personnages. Temps des clips,
  transitions et événements avancent toujours chaque frame. États et clips changés, seek et
  retour près d'une caméra posent immédiatement les os ; le root motion garde chaque frame.
  Les poses intermédiaires sont tenues, les os et matrices ne sont pas supprimés : conserver le
  plein débit quand des os servent au gameplay. Les vues viennent du rendu précédent et de la
  caméra principale courante ; un appel direct à `AnimationWorld::setViewPositions` fournit ses
  propres spectateurs, et une liste vide conserve le plein débit.
- **Skinning** : le rendu déforme les sommets sur le GPU. Chaque instance skinnée
  publie ses matrices d'os (transformation mondiale de l'os fois sa pose de référence) dans un
  buffer de la frame, dont l'adresse et l'offset voyagent dans les push constants avec les
  attributs de skinning du maillage. Les passes couleur, ombres, sélection et picking partagent la
  même fonction `vertexTransform`, si bien qu'un personnage projette son ombre et se sélectionne
  dans sa pose. Pour les matériaux standard opaques et découpés, les jalons 88–89 préparent les
  poses utiles en compute et les partagent entre passes et vues ; le vertex shader reste le
  chemin des shaders personnalisés, transparents et contours. Les colliders ne suivent pas la pose.
- **Éditeur** : le panneau **Animation** (ancrable, *Editor > Panels > Animation*) montre
  l'`Animator` de l'entité sélectionnée ou de son ancêtre : choix du clip, Play/Pause/Stop, boucle,
  vitesse, et une piste par os avec ses images clés. Hors mode Play, le panneau pose lui-même le
  squelette de la scène éditée — les os restent donc dans la dernière pose prévisualisée ; pendant
  Play, il suit le jeu et permet de mettre en pause et de se déplacer dans le clip. Il n'y a pas
  encore de marqueurs d'événements, ni d'édition des courbes.
- **Cache d'import** : le cache mémorise désormais la version des formats cuits
  (`artifactLayouts`). Changer la disposition d'un `.dvxasset` réimporte les assets concernés à
  l'ouverture du projet au lieu de les faire échouer au chargement.
- **Bac à sable** : `scripts/generate_sample_assets.py` fabrique `robot.glb`, un robot rigué à onze
  os avec les clips *Idle*, *Walk* et *Wave*. Dans l'arène, le composant C# `RobotGuide` le fait
  patrouiller, attendre à chaque extrémité et saluer le joueur qui s'approche, en changeant de clip
  avec un fondu de 0,25 s.

### Machines à états d'animation

- **Asset** : un fichier `.dvxanimator` (importeur `animator`, type `Animator`), comme
  l'*Animator Controller* d'Unity ou l'*AnimationTree* de Godot, partagé par tous les personnages
  qui le jouent. Il liste des **paramètres** (`float`, `int`, `bool`, `trigger`, avec leur valeur de
  départ), des **états**, des **transitions** et l'**état d'entrée**, ainsi que la place des nœuds
  dans le graphe de l'éditeur. Les états et les paramètres se nomment de façon unique ; les
  transitions désignent les états par leur nom (lisible et stable dans les diffs). Les conditions
  s'écrivent en appels : `greater("Speed", 0.1)`, `less`, `equals`, `not_equals` (entiers),
  `is("Grounded", true)`, `trigger("Jump")`. Une transition sans `from` part de n'importe quel état
  (« Any State »). `asset::validate` refuse un animator incohérent (entrée inconnue, noms en double,
  transition vers un état inconnu, test inadapté au type du paramètre…).
- **États** : un clip seul, un **arbre de mélange 1D** (des clips placés sur une ligne qu'un
  paramètre parcourt : marche vers course) ou **2D** (des clips placés sur un plan de deux
  paramètres, pondérés par interpolation en bandes de gradient, le *freeform cartesian* d'Unity :
  chaque clip a tout le poids à sa place, les poids varient en douceur entre elles). Les clips d'un
  arbre avancent à la même fraction de leur cycle, et l'état dure la moyenne de leurs durées selon
  leurs poids. Un état porte aussi une vitesse, un paramètre qui la multiplie, la boucle, et une
  **animation de sprite** : en entrant dans l'état, le `SpriteAnimator` de l'entité joue cette
  animation nommée de ses `.dvxframes` (l'état dure alors ses images divisées par leur cadence).
- **Transitions** : vérifiées dans l'ordre du fichier, la première dont toutes les conditions sont
  vraies et dont le **temps de sortie** est atteint (fraction du cycle de l'état depuis son début :
  1 à la fin) est prise ; sans condition, une transition part à la fin de l'état. Les déclencheurs
  qu'elle vérifie sont remis à zéro. L'état quitté continue d'avancer pendant le **fondu** (durée en
  secondes) et les deux poses se mêlent ; aucune transition n'est prise pendant un fondu.
- **Lecture** : le composant `Animator` gagne un champ `controller` ; avec lui, l'`AnimationWorld`
  joue la machine à états (le clip du composant est ignoré, `play` la reprend depuis l'entrée,
  `stop` y revient), sinon il joue son clip comme avant. Le root motion suit la pose finale. Une
  nouvelle version de l'asset (réimport, édition pendant le jeu) est reprise telle quelle : la
  machine garde son état s'il existe encore, les nouveaux paramètres prennent leur valeur de
  départ.
- **Jeu** : `AnimationWorld::setFloat`, `setInteger`, `setBool`, `setTrigger`, `resetTrigger`,
  `parameter`, `state`, `stateTime` et `status` (l'état, le fondu en cours, les paramètres), en C++
  ; en C#, `Animation.SetFloat`, `SetInteger`, `SetBool`, `SetTrigger`, `ResetTrigger`, `GetFloat`,
  `GetInteger`, `GetBool`, `GetState`, `IsInState` et `GetStateTime`. Un paramètre peut être posé
  avant que l'animator ne charge ; un nom inconnu du contrôleur est signalé une fois. L'API des
  jeux passe à 17 (le composant `Animator` change de disposition) et l'amorce C# à 14.
- **Éditeur** : le panneau **Animator** (ancrable, à côté d'*Output* la première fois ; *View >
  Animator*, double-clic sur un `.dvxanimator`, ou le bouton de son inspecteur) montre le graphe du
  contrôleur de l'`Animator` de l'entité sélectionnée, ou de l'animator choisi dans le FileSystem :
  nœuds *Entry* (flèche orange vers l'état d'entrée), *Any State* et états (nom et ce qu'ils
  jouent), transitions en flèches, côte à côte dans les deux sens. On déplace les nœuds, la vue
  (bouton du milieu ou droit, molette pour le zoom, bouton pour tout cadrer) ; clic droit : nouvel
  état, arbre 1D ou 2D, *Make Transition* (puis clic sur la cible), état d'entrée, suppression ;
  un clip glissé du FileSystem crée un état, ou devient le clip de l'état sous la souris. À gauche,
  les paramètres (ajout par type, renommage propagé aux conditions et aux arbres, valeur de
  départ). L'état ou la transition cliqué s'édite dans l'**inspecteur** (nom, entrée, mouvement,
  clips et seuils ou positions de l'arbre, animation de sprite, vitesse, boucle, transitions
  sortantes ; durée, temps de sortie, conditions, ordre), jusqu'à ce qu'une autre entité ou un autre
  asset soit choisi. Chaque changement terminé est enregistré dans le fichier (réimporté aussitôt)
  et forme une étape d'**annulation propre au panneau** (Ctrl+Z, Ctrl+Y, boutons), puisque les
  assets n'entrent pas dans l'historique de la scène ; un contrôleur incohérent n'est pas enregistré
  et la raison s'affiche. Pendant le jeu, l'état actif s'allume avec l'avancement de son cycle, le
  fondu en cours s'éclaire, et les paramètres montrent les valeurs du jeu, modifiables à la main
  (un bouton lève les déclencheurs). *New Animator* dans un dossier du FileSystem en crée un.
- **Bac à sable** : le robot de l'arène joue `assets/animators/robot.dvxanimator` : un arbre 1D
  mêle *Idle* et *Walk* selon `Speed`, que `RobotGuide` fait monter et descendre (accélération),
  et `Greeting` fait passer la couche *Gestures* à *Waving* quand le joueur approche (voir les
  couches ci-dessous). Le chevalier du jeu de plateformes joue
  `hero.dvxanimator` : ses états *Idle*, *Run*, *Jump* et *Fall* nomment ses animations de sprite,
  et `Hero2D` ne donne plus que `Speed`, `Grounded` et `VerticalSpeed`.

### Couches et masques d'os

- **Couches** : comme les *layers* d'Unity, un `.dvxanimator` porte plusieurs machines à états qui
  partagent ses paramètres (`asset::AnimatorLayer`, `AnimatorData::layers`). La première est la
  **couche de base** (*Base Layer*) : elle joue sur tout le squelette, à plein poids, et c'est le
  graphe d'avant (l'en-tête garde son état d'entrée, ses états et transitions viennent avant la
  première couche). Chaque autre couche est une section `[layer name=… entry=… blending=…
  weight=…]` suivie de ses propres états et transitions ; les noms d'états sont uniques dans leur
  couche. Le format passe à 2 (les fichiers en 1 se lisent comme leur seule couche de base), l'asset
  cuit à 2.
- **Mélange** : *Override* prend la place de la pose du dessous, os par os, selon le poids ;
  *Additive* lui ajoute l'écart de ses clips à leur première image (translation ajoutée, rotation
  composée en local, échelle multipliée), comme la pose de référence par défaut d'Unity : une
  respiration, le recul d'une arme. Les couches se posent dans l'ordre, chacune sur le résultat des
  précédentes ; le root motion ne vient que de la base.
- **Poids** : de 0 à 1 dans l'asset, remplacé par `setLayerWeight` (C++) ou
  `Animation.SetLayerWeight` (C#), puis multiplié par un **paramètre de poids** s'il en nomme un,
  comme la vitesse d'un état par son paramètre. Une couche de poids nul n'est pas évaluée et ne
  passe pas ses événements ; les autres passent ceux du clip le plus lourd de leur état.
- **Masques** : `mask` nomme des os mis dans le masque, `mask_excluded` des os laissés dehors,
  chacun avec les os sous lui ; l'os nommé le plus proche (lui-même ou au-dessus) décide. Un os
  qu'aucun ne nomme est dedans si `mask` est vide : sans liste, tout le squelette ;
  `mask_excluded = list("LegLeft")` seul, tout sauf la jambe. Les noms d'os plutôt qu'un asset
  `.dvxmask` à part : un masque sert d'ordinaire à une seule couche, et les clips désignent déjà
  les os par leur nom.
- **Couverture et fondus** : chaque pose porte, propriété par propriété, la part de poids des clips
  qui l'animent. Un état qui ne joue rien (l'*Empty* habituel d'une couche) ne couvre rien : le
  fondu vers *Waving* fait monter le bras de la pose du dessous vers le salut, au lieu de le prendre
  d'un coup.
- **Pose de repos** (*Write Defaults* d'Unity, *deterministic* de Godot) : les os dont un clip du
  contrôleur, toutes couches comprises, anime une propriété y reviennent à leur pose de repos (celle
  de l'entité au premier passage, avant tout clip) dans la mesure où les états joués les laissent
  libres. Avant, une propriété qu'un seul côté d'un fondu ou d'un arbre animait était prise entière
  de ce côté et restait où le dernier clip l'avait laissée : les jambes du robot restaient en pleine
  foulée après *Walk* → *Idle*, et un arbre à `Speed = 0.1` balançait déjà les jambes en entier.
  Tous les clips du contrôleur sont liés à son chargement, pour connaître ces os d'emblée.
- **Jeu** : `state(entity, layer)`, `stateTime(entity, layer)`, `setLayerWeight`, `layerWeight` ;
  `AnimatorStatus` décrit chaque couche (état, fondu, poids). En C#, `Animation.SetLayerWeight`,
  `GetLayerWeight`, `GetState(entity, layer)`, `IsInState(entity, state, layer)` et
  `GetStateTime(entity, layer)` ; l'amorce C# passe à 25.
- **Éditeur** : la colonne gauche du panneau Animator a deux onglets, *Parameters* et *Layers*. La
  liste des couches montre leur mélange (B, O, A), leur nom et leur poids (de départ, ou celui du
  jeu en direct, modifiable) ; un clic montre le graphe de la couche (son nom suit l'asset dans la
  barre d'outils) et la règle dans l'inspecteur : nom, mélange, poids, paramètre de poids, ordre,
  suppression, et le **masque** en arbre du squelette de l'entité suivie, cases cochées par os. Un
  clic sur un os l'applique à sa branche, et les listes sont réécrites au plus simple (rien pour
  tout le squelette, des branches laissées dehors, sinon les os mis dedans) ; *Whole Skeleton* les
  vide. Le + ajoute une couche qui commence dans un état *Empty*.
- **Bac à sable** : le salut du robot passe dans la couche *Gestures* (masque `ArmRight` et
  `Head`) : il salue le joueur en continuant sa patrouille, les jambes marchent, le bras droit et
  la tête saluent ; `RobotGuide.GestureWeight` règle la part du salut.

### Événements d'animation

Jalon 69, comme les pistes d'appel de méthode de Godot :

- **Un événement** est un nom à un instant d'une animation : un pas, un coup qui porte, un son. Le
  code l'entend quand l'animation passe dessus.
- **Rangés avec l'animation** :
  - un clip d'un modèle reste en lecture seule ; ses événements vont dans les réglages d'import du
    modèle, dans la section de son sous-asset du `.dvxmeta`, comme les pistes gardées à l'import de
    Godot. Les sections `[subasset]` prennent pour cela des propriétés, que leur importeur lit. Le
    clip les reçoit à l'import, et les suit partout où il joue ;
  - une animation de sprite les porte dans son `.dvxframes`, sur ses images.
- **Ce qui passe** :
  - un clip passe les événements depuis là où il était jusqu'à là où il est : autour de sa boucle,
    à l'envers quand il joue à l'envers, et celui de sa fin quand il s'y arrête. Un très long pas
    n'en passe que quelques boucles ;
  - une machine à états passe ceux du clip qui pèse le plus dans son état (dans un arbre de
    mélange). Pendant un fondu, seuls ceux de l'état vers lequel elle fond passent ;
  - un `SpriteAnimator` passe ceux des images où il arrive, et de la première image d'une
    animation qui commence. L'`AnimationWorld` fait maintenant avancer les sprites aussi.
- **Le code** :
  - les composants C# de l'entité de l'`Animator` ou du `SpriteAnimator` reçoivent
    `OnAnimationEvent(name)`, juste avant `LateUpdate`, quand les os sont déjà posés pour l'image ;
  - le C# lit aussi `Animation.Events`, et le C++ `context.animation->events()`, la liste de
    l'image dans l'ordre où les événements sont venus, avec leur entité.
- **Éditeur** :
  - le panneau Animation a une ligne *Events* au-dessus des pistes du clip. Un clic droit y ajoute
    un événement, un glisser le déplace, Suppr ou *Delete* l'efface, et son nom se change dans la
    barre ;
  - chaque changement est écrit dans le `.dvxmeta` du modèle, qui se réimporte ;
  - l'inspecteur d'un `.dvxframes` a un champ *Event* pour l'image choisie (des noms séparés par
    des virgules). Les événements suivent leurs images quand celles-ci bougent, arrivent ou
    partent.
- **Bac à sable** : un bruit de pas (`step.wav`, fait par le script des assets) suit le robot de
  l'arène (événements de *Walk* dans `robot.glb.dvxmeta`, joués par `RobotGuide`) et la course du
  chevalier (images 2 et 5 de *run*, jouées par `Hero2D` quand il touche le sol).

### Tweens et coroutines

- **Tweens** (`animation::TweenWorld`, `SystemContext::tweens`, `Tween` en C#) : un tween amène un
  **champ d'un composant** d'une valeur à une autre en un temps donné. Le champ tient un nombre,
  un vecteur, une couleur ou une rotation et se nomme « Composant.champ » : `Transform.position`,
  `UiRect.opacity`, `UiImage.color`, `PointLight.intensity` ou le champ d'un composant du jeu, C++
  ou C#. Tout ce que la réflexion décrit s'anime donc sans code propre à chaque propriété. Le
  tween part de la valeur du champ à la fin de son délai, ou d'une valeur donnée, et peut être
  relatif (ajouté au départ). Les rotations se donnent en degrés autour de x, y et z et passent
  par un slerp. Il boucle ou non (recommencer, aller-retour), un nombre de fois ou sans fin ; il se
  met en pause, reprend, s'arrête sur place ou saute à sa fin.
- **Résolus par nom à chaque frame** : un tween garde l'UUID de son entité et le nom de son champ,
  pas de pointeur, parce que le module du jeu et le C# se rechargent et que les composants
  bougent en mémoire. Il s'arrête avec son entité ou son composant. Les tweens écrivent une fois
  par frame, après les clips des `Animator` (un tween déplace une entité animée en entier) et
  avant la mise en page des interfaces et le calcul des transforms ; ils attendent quand
  l'éditeur met le jeu en pause. Leurs identifiants ne se répètent pas dans un processus : une
  poignée gardée d'une scène précédente ne désigne plus rien.
- **Séquences** (`playSequence`, `TweenSequence` en C# avec `Append`, `Join`, `AppendInterval`) :
  des étapes jouées l'une après l'autre, chacune faite de tweens joués ensemble puis d'une
  attente. Le temps d'une frame va aux tweens d'une étape ou à une attente, jamais aux deux.
- **Composant `Tweener`** : le même tween sans code, réglé dans l'inspecteur (champ, départ,
  arrivée, relatif, durée, délai, courbe, boucle, répétitions). Il démarre seul avec le jeu
  (*Play On Start*) ou quand le code le demande (`playTweener`, `Tween.PlayTweener`), et s'arrête
  quand le composant est retiré ; remis, il repart.
- **Courbes** : les 22 courbes classiques de Penner (`math::Ease`, `Ease` en C# : quadratique,
  cubique, sinus, exponentielle, back, élastique, rebond ; entrée, sortie, les deux) et des
  **courbes dessinées**. Une courbe dessinée est un asset `.dvxcurve` fait de clés (temps, valeur,
  pentes d'entrée et de sortie, spline d'Hermite) ; un tween ou un `Tweener` qui la nomme la suit
  à la place de sa courbe. Elle peut dépasser 1 (rebond, dépassement) ou redescendre.
- **Éditeur de courbes** : l'inspecteur d'une courbe la dessine sur une grille, avec ses clés et
  les poignées des pentes de la clé choisie à déplacer (Maj tourne un seul côté, Ctrl arrondit
  les valeurs au dixième), un double clic pour ajouter une clé, le menu d'une clé (lisse, plate,
  linéaire, supprimer), des préréglages (linéaire, entrée, sortie, les deux, dépassement, rebond)
  et les valeurs de la clé choisie. Chaque modification terminée réécrit le fichier, qui se
  réimporte ; un fichier changé ailleurs est relu. *New Curve*, dans le menu d'un dossier du
  FileSystem, en crée une et la montre dès son import.
- **Coroutines C++** (`runtime::Coroutine`, `CoroutineScheduler`, `SystemContext::coroutines`) : des
  coroutines C++20 qui attendent `co.wait(secondes)`, `co.nextFrame()`, `co.until(condition)` ou
  `co.tween(poignée)`. Chaque `co_await` rend le `SystemContext` de la frame où la coroutine
  reprend, puisque celui d'une frame ne vit que pendant elle. Elles reprennent pendant Update,
  après les systèmes, comme dans Unity. Elles s'arrêtent avec l'entité qui les possède, au
  remplacement de la scène, à l'arrêt du jeu et avant le rechargement du module : leurs cadres
  tiennent du code et des objets du module, et sont détruits avant lui (les destructeurs de leurs
  variables passent). Le planificateur garde la fonction qui a lancé une coroutine, pour qu'une
  lambda qui est elle-même une coroutine garde ses captures. Une exception termine la coroutine
  et va au journal.
- **Coroutines C#** : une méthode `async Coroutine` attend `Wait.Seconds`, `Wait.NextFrame`,
  `Wait.Until`, `Wait.While`, un tween ou une autre coroutine. `Coroutine` est un type « à la
  Task » avec son propre constructeur de méthode, qui confie ses attentes au planificateur du
  runtime plutôt qu'à des rappels. Lancée par un composant (dans ses méthodes, ses rappels de
  collision ou l'une de ses coroutines), une coroutine s'arrête avec lui ; sinon avec la scène. Le
  runtime installe pendant les phases un contexte de synchronisation : l'`await` d'une `Task`
  (`Task.Delay`, `Task.Yield`, une lecture de fichier) reprend pendant Update, sur le thread du
  jeu, et l'exception d'un `async void` va au journal. Une coroutine qui échoue passe son
  exception à celle qui l'attend ; si personne ne l'attend, elle est signalée à la frame suivante.
  Une coroutine arrêtée ne passe pas par ses blocs `finally`, et toutes s'arrêtent au
  rechargement du code, qui ne pourrait pas se décharger tant qu'elles le tiennent. Dans une
  méthode `async`, un tween joué sans être attendu demande `_ =` (avertissement CS4014).
- **Versions** : l'API des jeux passe à 13 (`SystemContext` gagne `tweens` et `coroutines`),
  l'amorce C# à 10.
- **Bac à sable** : la caisse du plateau tournant flotte par un `Tweener` qui suit la courbe
  dessinée `curves/Hover.dvxcurve` ; N passe du jour à la nuit en trois secondes par une
  coroutine C++ qui change la lumière par rapports égaux (100 000 lux à 0,3 passent par 170 au
  milieu) ; le bouton Sauvegarder dit « Sauvegardé » puis revient en fondu, par une coroutine C#
  qui attend ses tweens ; le menu principal apparaît en fondu.

### Particules

- **Simulation sur le CPU** (`particles::ParticleWorld`, `SystemContext::particles`, `Particles` en
  C#) : chaque émetteur est simulé par un job du pool du moteur (`JobSystem::parallelFor`), les
  émetteurs en parallèle, comme Shuriken dans Unity. Des dizaines de milliers de particules
  tiennent dans le budget ; le code du jeu lit et pilote les émetteurs sans aller-retour avec le
  GPU ; les collisions passent par la physique ; et l'aperçu de l'éditeur montre ce que le jeu
  montrera. Une simulation sur le GPU (des millions de particules) viendra à côté, pas à la place.
- **Réglages dans le composant** : `ParticleEmitter` porte tout l'effet, rangé dans l'inspecteur en
  sections repliables : *Emitter* (durée d'un cycle, boucle, préchauffage, maximum, espace du
  monde ou local, graine), *Emission* (par seconde, par mètre parcouru, salve à chaque cycle),
  *Shape* (point, sphère, demi-sphère, cône, boîte, cercle ; volume ou surface ; direction
  aléatoire), *Particles* (plages de durée de vie, vitesse, taille, rotation et rotation par
  seconde ; couleurs de naissance et de mort ; intensité), *Motion* (gravité, accélération,
  freinage, part du mouvement de l'émetteur, bruit tourbillonnant), *Over Life* (courbes de
  taille, d'opacité et de vitesse, les assets `.dvxcurve` du jalon 33), *Collision*, *Sub
  Emitter*, *Rendering* et *Trails*. Un effet se réutilise par un préfab, comme dans Unity. Ces
  sections viennent d'un indice de réflexion, `FieldHints::group`, que n'importe quel composant
  peut employer.
- **Identité et durée de vie** : l'état d'un émetteur (ses particules, ses traînées, son cycle)
  vit dans le `ParticleWorld`, pas dans la scène : il n'est ni sauvegardé ni copié, et une scène
  commence sans particules. Les émetteurs sont retrouvés chaque frame par leur entité et démarrent
  seuls (*Play On Start*) ; le code les joue, les arrête (en laissant finir ou en effaçant), les
  met en pause et émet d'un coup (`play`, `stop`, `pause`, `emit` ; `Particles.Play`, `Stop`,
  `Emit`… en C#). Une nouvelle scène, le début et la fin du jeu vident le monde.
- **Mouvement** : intégration semi-implicite, gravité du projet, accélération constante, freinage,
  bruit de gradient en trois dimensions qui évolue dans le temps. Les particules émises au rythme
  de l'émetteur se répartissent le long de son chemin pendant la frame, déjà en route, pour qu'un
  émetteur rapide laisse une traînée continue ; une salve ou une émission du code part de là où
  l'émetteur se tient. En espace local, les particules suivent l'émetteur ; la gravité est alors
  ramenée dans son repère.
- **Collisions** : pendant le jeu, un segment de la position précédente à la suivante interroge la
  physique (`PhysicsWorld::raycastSolid`, qui traverse les déclencheurs), depuis les workers : la
  physique ne fait pas de pas pendant ce temps. La particule rebondit (rebond et frottement), perd
  une part de sa vie, et peut déclencher un **sous-émetteur** : un autre émetteur, qui n'émet que
  là où une particule touche ou meurt (étincelles d'un impact, éclaboussures de pluie). Ces
  émissions sont appliquées après les jobs, sur le thread principal.
- **Traînées** : chaque particule garde les derniers points de son chemin (`trails`), et un
  composant `TrailRenderer` laisse un ruban derrière son entité (projectiles, balles, épées) :
  un point tous les quelques centimètres, qui vit un temps donné, avec largeur et couleur de la
  tête à la queue.
- **Rendu** : le `RenderWorld` reçoit des particules (position, taille, couleur, rotation, image
  de la planche, étirement) et des rubans (points et segments), par lots triés **avec les
  surfaces transparentes**, du plus loin au plus proche : une particule derrière une vitre est
  vue à travers. Les surfaces transparentes quittent donc la passe *Scene* pour une passe
  *Transparent* où la profondeur est attachée en lecture seule et lue en même temps
  (`DEPTH_READ_ONLY_OPTIMAL`, liaison 12 du set de la frame), ce qui donne des **particules
  douces** qui s'estompent au contact des surfaces. Les particules d'un lot en alpha sont triées
  sur le CPU ; les lots additifs ne le sont pas. Un seul pipeline mélange des couleurs
  prémultipliées : une particule additive sort un alpha nul, qui s'ajoute.
- **Apparence** : face à la caméra, étirée le long de son mouvement (étincelles, pluie), couchée
  ou dressée ; texture (sans texture, un disque doux), planches d'images jouées sur la vie ou
  tirées au hasard ; couleurs relatives à l'exposition comme l'émission des matériaux, au-dessus
  de 1 elles alimentent le bloom ; ou **éclairées** comme une surface mate tournée vers la caméra
  (soleil et ses ombres, ciel, lumières locales), pour la fumée et la poussière.
- **Éditeur** : les émetteurs de la scène éditée jouent en aperçu dans la vue, sans collisions ;
  l'inspecteur d'un émetteur ajoute *Restart*, *Stop* et le nombre de particules vivantes.
  Mettre le jeu en pause fige ses particules.
- **Versions** : l'API des jeux passe à 14 (`SystemContext::particles`), l'amorce C# à 11.
- **Bac à sable** : sur la balise de gauche de la scène `sandbox`, un feu additif qui rétrécit et
  une fumée éclairée qui grandit et s'estompe (courbes `Shrink`, `Grow`, `FadeInOut`) ; sur celle
  de droite, une fontaine d'étincelles étirées avec leurs traînées. Dans l'arène, les balles
  lancées laissent une traînée, et une cible touchée rejoue, là où la balle l'a frappée, la salve
  d'étincelles d'un émetteur qui rebondissent sur le sol (`code/Target.cs`).

### Sprites et jeux 2D

- **Dans le rendu 3D** : un sprite est un rectangle de texture posé dans le plan XY de son entité,
  face à +Z, dessiné dans la passe *Transparent* avec les surfaces transparentes et les
  particules, dans les unités du monde (mètres). 2D et 3D se mélangent comme dans l'URP 2D
  d'Unity : un sprite passe derrière un mur, une particule devant un sprite, et le post-traitement
  s'applique à tout. Les sprites ne s'écrivent pas dans la profondeur : ils testent celle des
  surfaces opaques, et se couvrent entre eux dans leur ordre de dessin.
- **Découpés à l'import de la texture** (comme Unity) : les réglages d'import d'une texture
  (`sprite_mode`) en font un sprite (`single`) ou la découpent en grille (`grid`, `columns` et
  `rows`, cellules de gauche à droite puis de haut en bas, cellules vides écartées). Chaque sprite
  est un **sous-asset** de la texture (`AssetType::Sprite`, clé = numéro de la cellule, qui garde
  son UUID d'un import à l'autre) : son rectangle en pixels, la taille de la texture, les **pixels
  par unité**, le **pivot** (où se tient l'entité, de (0, 0) en bas à gauche à (1, 1) en haut à
  droite) et les **bords** gardés par les modes découpé et répété. Sous les pixels transparents
  d'une texture de sprites, l'import étend la couleur des pixels voisins, pour qu'un filtrage lisse
  ne fasse pas de liseré sombre. Un sprite glissé du FileSystem dans la vue crée une entité qui le
  montre, sous la souris.
- **Filtrage** : `filter = "nearest"` est un réglage d'import de toute texture (format de texture
  cuit en version 3) : le pixel art reste net. Chaque texture du tableau bindless a son sampler à
  côté d'elle (`textureSamplers[]`, liaison 8 du set global), lisse ou au plus proche : tous les
  shaders qui lisent une texture (matériaux, interface, particules, sprites) respectent le réglage
  sans rien savoir de plus.
- **Composant `SpriteRenderer`** (le nom d'Unity, comme `MeshRenderer`) : le sprite, une teinte et
  une intensité (au-dessus de 1, le bloom), retournements horizontal et vertical autour du pivot,
  mode de dessin (**simple** à la taille de ses pixels, **découpé en neuf** dont le milieu s'étire,
  **répété** dont le milieu se répète, à la taille du composant), **couche de tri** et **ordre**
  dans la couche, mélange alpha ou additif, et **éclairé** en option : par défaut, les couleurs
  sont montrées telles quelles, quelle que soit l'exposition, comme les particules ; éclairé, le
  sprite est une surface mate tournée vers la caméra (soleil, ciel, lumières), sans éclairage 2D
  dédié pour l'instant. Le découpage en neuf et la répétition se font par pixel dans le shader
  (`shaders/sprite.slang`), sur un seul quad, avec les pentes d'une projection continue pour que
  les coutures ne changent pas de niveau de mip.
- **Tri** (comme Unity) : des **couches de tri nommées** dans les réglages du projet
  (`[sorting_layer]`, onglet *Sorting* : ajouter, renommer, monter, descendre, retirer ; *Default*
  toujours présente), puis l'**ordre** dans la couche, puis la distance (le carré de la distance
  à une caméra en perspective, la profondeur le long d'une caméra orthographique), la plus loin
  d'abord. Les surfaces transparentes et les particules sont dans *Default*, à l'ordre 0 : un
  sprite de *Foreground* passe devant elles, où qu'il soit. Un sprite nomme sa couche : renommer
  une couche laisse ses sprites dans *Default* jusqu'à ce qu'ils la nomment de nouveau. Les
  sprites vus sont triés sur le CPU et envoyés dans cet ordre ; les sprites qui se suivent entre
  deux autres dessins partent en un seul appel instancié.
- **Animation image par image** (comme le `SpriteFrames` de Godot) : un asset `.dvxframes` porte
  les **animations nommées** d'un personnage (*idle*, *run*, *jump*…), chacune avec ses sprites,
  sa cadence et sa boucle. Le composant `SpriteAnimator` en joue une par son nom (vide : la
  première), à une vitesse (négative : à l'envers) ; nommer une autre animation la reprend à sa
  première image, une animation sans boucle s'arrête sur sa dernière et éteint `playing`. Son
  image (`frame`) choisit ce que montre le `SpriteRenderer`, dans l'éditeur aussi : elle pose le
  sprite. Les animateurs avancent pendant le jeu seulement (`animation::updateSpriteAnimators`,
  après les clips), et se mettent en pause avec lui. En C#, les champs sont ceux du composant, et
  `animator.Play("run")` joue une animation sans la reprendre si elle joue déjà : on l'appelle à
  chaque frame depuis une machine à états.
- **Caméra orthographique** : `Camera::projection` (*perspective* ou *orthographic*),
  `orthographic_size` (la moitié de la hauteur montrée, en mètres) et `far_plane` ; la profondeur
  reste inversée, de 1 au plan proche à 0 au plan lointain. Les cascades d'ombre et les clusters
  de lumières se calculent sur un **volume de vue** (demi-taille à une distance = demi-taille
  d'origine + pente × distance), qui décrit les deux projections. Le ciel d'une vue
  orthographique se voit comme d'une perspective de 60° : une toile de fond qui tourne avec la
  caméra sans se déplacer avec elle. *Create > 2D camera* place une caméra orthographique aux
  couleurs gardées telles quelles (tonemapping *None*, sans anticrénelage ni occlusion).
- **Type de scène** : comme la racine d'une scène Godot est un `Node2D` ou un `Node3D`, une scène
  est **2D** ou **3D** (`scene::SceneKind`), écrit dans son en-tête : `[scene format=1 kind="2d"]`.
  Une scène écrite avant le type est classée à la lecture (`scene::inferSceneKind`) : 2D si sa
  caméra principale (ou sa première) est orthographique, ou, sans caméra, si elle dessine sprites,
  tuiles ou interfaces et aucun maillage ; 3D sinon. *Scene > New 2D Scene* et *New 3D Scene*
  créent depuis le 2026-11-03 des scènes entièrement vides ; Ctrl+N et le bouton + d'onglet créent une
  scène du type de l'écran montré. *Scene > Scene Kind* change le type, avec son annulation.
- **Écrans 2D et 3D** (comme Godot) : une scène se voit dans l'écran de son type, qui s'ouvre avec
  elle. L'écran de l'autre type reste cliquable mais ne montre **rien** de la scène : un ciel
  neutre gris à exposition fixe, la grille et une ligne qui dit où la scène s'édite ; ni
  sélection, ni gizmo, ni dépôt. Seule exception : l'écran 2D d'une scène 3D, où s'éditent ses
  **interfaces**. Chaque écran montre tout ce que sa scène contient : une scène 2D montre ses
  maillages dans l'écran 2D, vus de face, et une scène 3D ses sprites dans l'écran 3D. La 2.5D
  (sprites parmi des modèles, caméra orthographique ou non) est donc une scène 3D, comme dans
  Godot (`Sprite3D`, caméra 3D). Ainsi rien de la scène ne se voit mal, ni ne disparaît.
- **Écran 2D de l'éditeur** : le viewport vu de face, sans perspective : la caméra de l'éditeur
  regarde le plan XY en orthographique ; clic droit ou milieu pour glisser, molette pour zoomer
  vers la souris, F pour cadrer ; grille du plan XY qui s'adapte au zoom, axes X et Y colorés ; le
  gizmo garde les poignées du plan (X, Y, le plan XY, le centre, la rotation autour de Z). La
  caméra d'une scène orthographique montre sa boîte. Les sprites se choisissent au clic et au
  rectangle (sur le GPU, à leurs pixels visibles, dans leur ordre de dessin) et s'entourent quand
  ils sont sélectionnés. Le jalon 35 avait mis un bouton 2D dans la barre du viewport, à la
  manière d'Unity, l'écran 2D ne sachant alors dessiner que des rectangles d'interface : ce
  raccourci allait contre la disposition de Godot que suit l'éditeur, et il a été retiré.
- **Inspecteurs** : une texture montre son aperçu, avec la grille de découpe et les pivots, ses
  réglages d'import (couleur, normal map, mipmaps, compression, qualité, filtrage) et ses sprites
  (mode, pixels par unité, colonnes et lignes, pivot prédéfini ou libre, bords), et *New Sprite
  Frames* crée à côté d'elle des animations de tous ses sprites. Des sprite frames montrent leurs
  animations (ajouter, retirer, renommer, cadence, boucle), un aperçu qui joue, et leurs images :
  un sprite ou une texture glissés du FileSystem s'ajoutent, un clic droit déplace, duplique ou
  retire. Les aperçus font partie des panneaux rendus avec `Devex::Ui`.
- **Versions** : l'API des jeux passe à 15 (la caméra a changé de disposition) ; l'amorce C# ne
  change pas, les vues des composants étant générées.
- **Bac à sable** : la scène `platformer` (Tab depuis l'arène) est un petit jeu de plateformes en
  pixel art généré (`assets/textures/2d`, `assets/sprites`) : un chevalier court et saute (`Move`,
  `Jump`), ramasse des pièces qui tournent et flottent (étincelles, son, compteur), devant un
  coucher de soleil répété qui défile plus lentement que le sol, un mur de briques éclairé par une
  torche vacillante (particules, lumière et `Tweener`), et des herbes dans la couche
  *Foreground*. Le niveau est une carte de tuiles depuis le jalon 36 (voir *Tuiles*), et le jeu
  bouge par la physique 2D depuis le jalon 37 (voir *Physique 2D*). Le jeu est en C#
  (`code/Platformer.cs`).

### Tuiles

- **Composant `Tilemap`** (comme Unity et Godot, les cellules vivent dans le composant) : un
  tileset, la taille d'une cellule en mètres, une teinte, une couche de tri et un ordre, éclairé
  ou non. La cellule (x, y) couvre [x, x + 1) × [y, y + 1) cellules depuis l'origine de l'entité,
  y vers le haut, dans son plan XY ; chaque tuile remplit sa cellule, sans pivot. Une cellule
  garde le numéro de sa tuile sur 14 bits (0 pour aucune) et deux bits qui la **retournent**
  (horizontalement et verticalement).
- **Par blocs** : les cellules sont rangées par blocs de 16 × 16 ; la scène les enregistre dans
  le champ `blocks`, une chaîne par bloc (`"x,y:"` puis ses 256 cellules en base64, deux octets
  chacune, ligne par ligne depuis le bas), triées par ligne puis par colonne, sans les blocs
  vides. Une carte se copie avec son entité, se modifie dans un préfab et s'annule comme tout
  champ ; les diffs changent d'une ligne par bloc touché. `scene::TileGrid` lit les blocs,
  change beaucoup de cellules et les réécrit ; `tileAt` et `setTile` changent une cellule sans
  décoder toute la carte ; `cellAt` et `cellCenter` passent du monde aux cellules. Le champ est
  caché de l'inspecteur par un nouvel indice de réflexion, `FieldHints::hidden`.
- **Tilesets** (comme le `TileSet` de Godot) : un asset `.dvxtileset` liste ses tuiles, chacune
  avec un numéro stable (les cellules le gardent quand d'autres tuiles sont ajoutées ou
  retirées), un sprite, une **collision** (*none*, *full* : solide de tous côtés, *top* : tient ce
  qui arrive d'en haut et laisse passer par-dessous, *polygon* : contour personnalisé), des **images d'animation** avec leur cadence
  (eau, lave, torches), et des **données** libres pour le jeu (`"water"`, `"damage=5"`). Les
  collisions servent au code du jeu et, depuis le jalon 37, à la physique 2D
  (`TilemapCollider2D`).
- **Rendu** : une carte est un lot parmi les sprites. L'extraction résout chaque tuile une fois
  par carte (le sprite de son image à l'instant, la texture, les retournements en échangeant les
  coordonnées de texture) ; le renderer trie les cartes avec les sprites par couche, ordre et
  distance (depuis le milieu de leurs tuiles), écarte les tuiles hors de la vue et envoie celles
  qui restent à la suite dans le buffer des sprites : les sprites et les cartes qui se suivent
  partent en un seul appel instancié. Une carte se choisit au clic sur ses tuiles, et s'entoure
  quand elle est sélectionnée. Les tuiles animées suivent une horloge qui avance dans l'éditeur
  et s'arrête quand le jeu est en pause.
- **Peinture** : sous la `Tilemap` de l'entité inspectée, les outils **Paint**, **Erase**,
  **Rectangle**, **Fill** (les cellules pareilles qui se touchent ; les vides seulement dans le
  rectangle des cellules peintes) et **Pick**, les retournements, et la palette des tuiles du
  tileset. Dans la vue (2D ou 3D, le rayon rencontre le plan de la carte), le clic gauche peint en
  glissant, sans trou entre deux positions ; Maj efface, Ctrl prend la tuile ; clic droit ou
  milieu déplacent la vue ; Échap arrête. La vue montre les cellules autour de la souris, le
  cadre de ce qui va changer et la tuile à peindre, pâle ; la sélection et le gizmo attendent.
  Chaque trait est **une étape d'annulation** du champ `blocks`.
- **Inspecteur d'un tileset** : sa palette, où l'on glisse des sprites ou une texture entière ;
  pour la tuile choisie, son sprite, sa collision, ses données, ses images d'animation (glissées
  aussi) et leur cadence ; *Remove Tile*. *New Tileset* dans un dossier du FileSystem, ou depuis
  une texture découpée (une tuile par sprite).
- **Code** : C++ par `scene::TileGrid`, `tileAt`, `setTile`, `cellAt`, `cellCenter` et
  `AssetManager::tileset` ; C# par `Tilemaps.GetTile`, `SetTile` (retournée ou non), `CellAt`,
  `CellCenter`, `GetCollision` et `GetData`. L'amorce C# passe à 12.
- **Collisions par points** : le mode **Polygon** ajoute à `TileData` un contour simple de 3 à
  64 points normalisés dans la cellule, de (0, 0) en bas à gauche à (1, 1) en haut à droite, et
  `collisionOneWay`. Les formes concaves sont acceptées, les trous, intersections, contacts entre
  arêtes non voisines, points hors cellule et surfaces nulles sont refusés. `validateTileCollision`
  vérifie le contour ; `decomposeTileCollision` le découpe par oreilles, puis fusionne les morceaux
  convexes jusqu'à huit sommets pour Box2D. Les points de l'auteur sont conservés tels quels.
  Dans l'Inspector, **Collision Shape** affiche le sprite sur un damier : **Draw**, points posés au
  clic, fermeture au premier point ou **Finish**, déplacement par glisser, ajout sur une arête et
  suppression au clic droit. **Snap to Pixels**, **One Way**, **Rectangle**, **Undo/Redo**, **Revert**
  et **Apply** complètent le brouillon ; seul **Apply**, sur un contour fermé valide, modifie la
  ressource. Les copies peintes partagent la forme et respectent les retournements de cellule.
  Un filtre d'inspecteur qui trouve une propriété de cet éditeur conserve la carte entière
  (`Section::filterTogether`), y compris le dessin et **Apply**.
  Le fichier source passe au **format 3** (`collision_points = list(vec2(...), ...)`,
  `collision_one_way`), avec lecture des formats 1 et 2 ; artefact Tileset **4**, importeur **2**.
  L'API native du jeu passe à **35** car `TileData` change de disposition ; les modules sont
  reconstruits. C# garde les valeurs 0/1/2 de `None`/`Full`/`Top` et ajoute `Polygon = 3`.
- **Terrains** (jalon 63, comme ceux de Godot 4) : un tileset a des **ensembles de terrains**,
  chacun dans un mode : *coins et côtés* (47 tuiles pour un terrain complet, coins intérieurs
  compris), *coins* ou *côtés* (16 tuiles). Chaque ensemble a ses terrains, nommés et colorés
  (herbe, terre, eau). Une tuile d'un ensemble nomme le terrain de son milieu et celui de chaque
  côté et coin que le mode lit (ses « bits », -1 pour rien). Un bit qui nomme un autre terrain
  de l'ensemble fait une transition (de la terre bordée d'herbe). Sa **probabilité** départage
  les variantes qui ont le même motif.
- **Retournements** : un ensemble peut permettre aux pinceaux de **retourner** ses tuiles,
  horizontalement et/ou verticalement, ce que les cellules savent déjà faire. Un bord dessiné une
  fois sert ainsi des deux côtés. Une tuile retournée ne sert qu'aux motifs qu'aucune tuile ne
  dessine telle quelle.
- **Format** : le `.dvxtileset` passe au format 2 : des sections `[terrain_set mode= mirror_x=
  mirror_y=]` suivies de leurs `[terrain name= color=]`, et `terrain_set=`, `terrain=`, `bits =
  list(...)` et `probability` sur les tuiles. Les fichiers au format 1 se lisent toujours, et
  l'artefact passe à la version 2.
- **Pinceau de terrain** (`scene::paintTerrain`, l'algorithme de Godot 4). Les points où les cases
  se rencontrent (milieux, côtés, coins) reçoivent des demandes :
  - le milieu de chaque case peinte demande le terrain peint ;
  - en **Connect**, un côté le demande quand la case d'en face est peinte ou de ce terrain, et un
    coin quand les trois autres cases le sont ;
  - en **Path**, seul le côté entre une case et la suivante le demande (routes, rivières) ;
  - les autres points prennent le terrain que nomment le plus de cases qui s'y touchent ; à
    égalité, celui d'une case qui ne change pas, puis un terrain plutôt que rien.

  Les cases peintes, puis leurs voisines, choisissent chacune le motif qui froisse les demandes
  les plus légères sans toucher à ce que rien ne demande. Ce choix lie les cases suivantes.
  Gommer avec le pinceau vide la case de tous côtés, et ses voisines se ferment. Parmi les tuiles
  d'un même motif, la probabilité choisit, toujours la même pour une même case. Une case dont la
  tuile montre déjà le motif la garde, même une variante choisie à la main. Un terrain sans tuile
  ne peint rien. Les tuiles hors des terrains restent en place et comptent comme un bord.
- **Éditeur, peinture** : sous la `Tilemap`, des onglets **Tiles** et **Terrains**. En terrains,
  la palette montre chaque terrain par sa tuile pleine et sa couleur, avec **Connect** ou
  **Path**. Paint, Erase et Rectangle peignent des terrains, Fill les cases du même terrain, et
  Pick prend le terrain de la case. La vue montre, pâles, les tuiles qui vont changer, voisines
  comprises.
- **Éditeur, tileset** : l'inspecteur d'un tileset a une carte **Terrains** (les ensembles avec
  leur mode et leurs retournements, les terrains avec leur nom et leur couleur). Au-dessus de la
  palette, **Paint Terrain** choisit un terrain, qui se peint au clic et au glissé sur les neuf
  parts des tuiles (milieu, côtés, coins), le clic droit effaçant. La carte d'une tuile montre son
  terrain et sa probabilité.
- **Code des terrains** : C++ `scene::paintTerrain` sur une `TileGrid` ou une `Tilemap`,
  `terrainOf`, `terrainPattern` et `TilesetData::findTerrain` ; C# `Tilemaps.SetTerrain` (des
  cases ou une seule), `SetTerrainPath`, `GetTerrain` et `FindTerrain`. L'API des jeux passe
  à 20, l'amorce C# à 23.
- **Bac à sable, terrains** : la planche `tiles.png` gagne une rangée (bas du sol, bouts de
  plateforme fine, colonne, bloc seul), faite à partir des quatre tuiles de sol. Le tileset a
  trois ensembles en mode côtés, retournés horizontalement : le sol (12 tuiles couvrent les 16
  motifs), les corniches et l'eau. Une île flottante et un bloc seul du niveau sont peints au
  pinceau de terrain.
- **Bac à sable** : le niveau du jeu de plateformes est une `Tilemap` (`assets/tiles/platformer`,
  planche `assets/textures/2d/tiles.png`) : herbe et terre (bords retournés), corniches de pierre
  qu'on traverse par-dessous, caisses, piliers de pierre, fleurs, panneau, et un bassin d'eau
  animée. Le chevalier revient au départ quand il tombe à l'eau, en lisant les données du
  tileset (`code/Platformer.cs`) ; il bute contre les tuiles et se pose sur les corniches par la
  physique 2D depuis le jalon 37.

### Éclairage 2D

Jalon 64, comme l'éclairage 2D de Godot : à part des lumières 3D, qui n'éclairent que ce qui est
*lit* comme une surface mate.

- **Composants** :
  - `PointLight2D` éclaire autour de son entité jusqu'à son rayon, avec une couleur, une énergie,
    une décroissance et une hauteur (lue par les normal maps) ;
  - `DirectionalLight2D` éclaire de loin, le long de l'axe -Y de son entité (le soleil, la lune),
    avec une hauteur de 0 (rasante) à 1 (d'aplomb) ;
  - `LightOccluder2D` porte un contour, fermé ou non, dans le plan XY de son entité ;
  - `CanvasModulate` teinte tout le 2D (nuit, grotte) ; le premier trouvé compte.

  Les lumières 2D et leurs ombres valent dans le plan XY du monde, quelle que soit la profondeur
  des sprites.
- **Ce qu'elles éclairent** : chaque sprite et chaque tilemap ont un masque de lumière, et
  chaque lumière un masque des éléments qu'elle éclaire, comme `light_mask` et
  `range_item_cull_mask` chez Godot. Un sprite ou une tilemap *unshaded* échappe aux lumières 2D
  et à la teinte. Le réglage *lit* (surface mate éclairée en 3D) reste tel quel : la lumière 2D
  s'ajoute à son résultat. Les particules gardent leurs couleurs (une flamme reste vive).
- **Couleur d'un pixel** : sa couleur (déjà éclairée en 3D s'il est *lit*) fois la teinte du
  canevas, plus sa couleur fois la somme des lumières 2D. Une lumière ponctuelle s'éteint en
  `(1 - d / rayon)^décroissance`. Avec une normal map, la lumière est multipliée par N·L, la
  lumière posée à sa hauteur au-dessus du plan ; sans normal map, rien de plus, comme chez Godot.
- **Normal maps** (le `CanvasTexture` de Godot) : un réglage d'import de la planche,
  `normal_texture = asset(...)`, nomme une texture de même disposition, importée avec *Normal
  map*. Tous les sprites de la planche la partagent : leurs tuiles et leurs animations sans rien
  régler d'autre. Le vert monte, le rouge va à droite. Un sprite retourné, ou une tuile dont les
  coordonnées sont échangées, retourne ses normales.
- **Ombres**, comme les cartes d'ombre 1D de Godot :
  - une lumière qui a des ombres garde 1024 distances jusqu'à l'occulteur le plus proche : une
    par direction autour d'une lumière ponctuelle, une par bande parallèle pour une lumière
    directionnelle ;
  - ces bandes couvrent ce que voit la caméra, et partent assez loin en amont pour que les
    occulteurs hors de la vue y jettent leurs ombres ;
  - les arêtes des occulteurs y sont tracées sur le CPU, à chaque image (`render::pointShadow2D`,
    `directionalShadow2D`, `Light2D.hpp`) ;
  - un pixel plus loin que la distance gardée est dans l'ombre. Ses bords se floutent d'autant
    plus qu'il est loin derrière l'occulteur (cinq lectures) ;
  - l'ombre d'une lumière directionnelle s'arrête à sa portée derrière l'occulteur.

  Le masque d'ombre d'une lumière choisit ses occulteurs (`shadow_item_cull_mask` de Godot). Un
  occulteur fait de l'ombre à ce qui est derrière son bord, lui compris. Au plus 64 lumières 2D
  par image, dont 16 avec des ombres.
- **Tuiles qui occultent** : un réglage *Occluder* par tuile du tileset (`occluder=true` ; artefact
  version 3) fait de toute la case un occulteur, comme une couche d'occlusion de Godot. Les côtés
  de ces cases qui donnent sur une case qui n'occulte pas sont joints le long des lignes et des
  colonnes (`runtime::tileOccluderOutline`). Le masque d'occultation est sur la `Tilemap`.
- **Rendu** : les lumières vues (cercle contre le rectangle du plan que voit la caméra) et leurs
  distances partent dans deux tampons par image, lus par adresse dans le shader des sprites. Les
  sprites portent leur masque et leur normal map dans le bourrage de leur structure. La teinte et
  le nombre de lumières passent par les constantes poussées, qui passent à 64 octets.
- **Éditeur** :
  - les quatre composants dans la fenêtre de création (2D), avec leurs icônes ;
  - un soleil pour chaque lumière dans la vue, avec son rayon une fois sélectionnée, ou la
    direction de sa lumière ;
  - les contours des occulteurs toujours dessinés, plus vifs une fois sélectionnés ;
  - les masques en huit boutons numérotés (nouvel indice de réflexion `bits`) ;
  - la ligne *Normal Map* d'une texture découpée, et l'interrupteur *Occluder* d'une tuile.
- **Code** : C++ `render::RenderLight2D`, `RenderOccluder2D` et `RenderWorld::canvasModulate`
  pour qui remplit le monde à la main. En C#, les vues générées des composants (`PointLight2D`,
  `SpriteRenderer.LightMask`…). Un Tweener peut animer `PointLight2D.energy`. L'API des jeux
  passe à 21.
- **Bac à sable** : le jeu de plateformes passe au soir. Un `CanvasModulate` le teinte, et la
  torche devient une `PointLight2D` à ombres dont le Tweener fait vaciller l'énergie. Le mur de
  briques a une normal map générée de son motif (`bricks_n.png`). Les corniches et le pilier
  occultent : la corniche jette un coin d'ombre, et le pilier assombrit sa gauche.

### Physique 2D

- **Moteur** : Box2D 3.1 (MIT), par vcpkg (`box2d`), derrière le module `Physics2D` : son API
  publique (`devex/physics2d/Physics2DWorld.hpp`) ne montre aucun type de Box2D. Un monde 2D existe
  à côté du monde 3D pendant le jeu ; les deux partagent la gravité (X et Y) et les 16 couches du
  projet, mais ne se touchent pas. Une entité simulée en 2D bouge en X et Y et tourne autour de Z ;
  sa profondeur, son échelle et ses rotations autour des autres axes restent.
- **Composants** (module `Scene`) : `RigidBody2D` (type `static`, `kinematic` ou `dynamic`, masse
  répartie sur l'aire des colliders, frottement, rebond, amortissements, échelle de gravité,
  couche, rotation bloquée, collision continue, vitesses) ; `BoxCollider2D`, `CircleCollider2D`,
  `CapsuleCollider2D` (debout sur Y) et `PolygonCollider2D` (3 à 8 points, enveloppe convexe),
  dimensionnés dans l'espace de leur entité dont ils suivent l'échelle, `trigger`, et `one_way`
  pour la boîte et le polygone ; `TilemapCollider2D` ; `CharacterController2D`. Mêmes règles qu'en
  3D : un `RigidBody2D` forme un corps avec les colliders 2D de son entité et des descendants sans
  `RigidBody2D` à eux ; des colliders sans `RigidBody2D` au-dessus d'eux forment un corps statique.
- **Synchronisation** : comme en 3D, une signature des réglages et des formes (placées dans le
  repère du corps) crée, reconstruit et retire les corps ; un corps déplacé par le jeu est
  téléporté, un cinématique suit son entité (`b2Body_SetTargetTransform`, sa vitesse porte ce qui
  le touche), une vitesse modifiée est appliquée ; après le pas (4 sous-pas), les corps dynamiques
  écrivent leur `Transform`, leurs vitesses et les transformées de leurs descendants. Le monde 2D
  fait son pas juste après le 3D, et s'interpole de même.
- **Filtrage** : bits de catégorie de Box2D : les 16 couches pour les formes pleines et les
  personnages, un bit pour les corniches, un pour les déclencheurs, que les formes pleines listent
  dans leur masque. Les couches et le drapeau de chaque forme vivent aussi dans ses données
  utilisateur, où les requêtes du jeu les lisent.
- **Collisions à sens unique** (*one way*) : une corniche tient ce qui arrive d'en haut et laisse
  passer par-dessous et par les côtés. Les corps dynamiques passent par le rappel *pre-solve* de
  Box2D : le contact vaut si la normale sort de la corniche vers le haut et si le corps n'est pas
  déjà enfoncé de plus de 5 cm. Les personnages ne touchent jamais les corniches par leur corps :
  leur déplacement les traite (plus bas).
- **Collider de tuiles** (`TilemapCollider2D`, comme le *TilemapCollider2D* d'Unity avec son
  *CompositeCollider*) : les tuiles *full* de chaque ligne se fusionnent en bandes, puis les bandes
  de même largeur empilées en rectangles ; les tuiles *top* d'une ligne deviennent une corniche d'un
  dixième de cellule en haut des cellules. Les rectangles sont gardés tant que les blocs de la carte
  et le tileset restent les mêmes : peindre pendant le jeu reconstruit le corps. `tileRectangles`
  est public et testé seul ; l'éditeur dessine les mêmes rectangles. Les cellules **Polygon** sont
  exclues de cette fusion : `tilePolygons` décompose une fois chaque type de tile puis place ses
  morceaux convexes dans les cellules avec leurs retournements. La physique applique Cell Size et
  le Transform comme aux autres colliders. Le cache garde la référence immuable du tileset pour
  reconstruire les formes à son rechargement. Le viewport dessine le contour original, sans les
  arêtes internes de décomposition, et indique les plateformes à sens unique.
- **Personnage 2D** (`CharacterController2D`, « move and slide » comme Godot, sur le *mover* de
  Box2D 3.1) : une capsule posée sur la position de l'entité (rayon, hauteur), pente et marche
  maximales, échelle de gravité, force de poussée, couche ; `velocity`, `grounded` et
  `ground_normal` sont l'état du jeu (plus bas). À chaque pas, avant le pas de Box2D : sans sol,
  la gravité s'ajoute ; debout, elle ne s'accumule pas et la vitesse du sol porte le personnage.
  Jusqu'à 5 itérations recueillent les plans en contact (`b2World_CollideMover`), les résolvent
  (`b2SolvePlanes`) et avancent jusqu'au premier obstacle (`b2World_CastMover`, et un lancer de
  capsule pour les corniches) ; la vitesse est coupée par ce qui arrête. En marchant, ce qui est
  trop raide (pentes, coins des marches) devient un mur vertical, que le personnage ne gravit pas
  en glissant ; une **marche** (montée de `step_height`, avancée, descente) le fait passer sur
  plus haut que lui, s'il retombe sur un sol plus haut que son départ ; en descente de pente ou de
  marche, il reste **collé au sol** ; posé à moins de 5 cm d'un sol, il s'y **pose**. Le **sol** est
  une surface assez plate sous la capsule, ou le coin d'un dessus plat (un court rayon à côté du
  coin le trouve) : un personnage tient au bord d'une plateforme sur son arrondi. Une corniche
  n'arrête le personnage que si ses pieds étaient au-dessus au début du pas et s'il ne monte pas
  vers elle ; une corniche déjà traversée le laisse passer. Il **pousse** les corps dynamiques
  rencontrés de côté jusqu'à sa vitesse, avec au plus sa force de poussée. Un corps cinématique
  suit la capsule, pour les déclencheurs, les requêtes et les corps qui tombent dessus ; comme en
  Box2D les corps cinématiques ne touchent ni les statiques ni les cinématiques, un personnage n'a
  de contacts qu'avec les corps dynamiques et les déclencheurs.
- **Points des plans** : Box2D 3.1.1 donne le point de `b2PlaneResult` dans le repère du corps
  touché ; le monde le passe en coordonnées du monde (la règle des corniches, et le coin du sol, le
  demandent).
- **Contacts** : `Begin`/`End` par paire d'entités, déclencheur ou non, depuis les événements de
  contact et de capteur de Box2D (activés sur toutes les formes). Le monde compte les paires de
  formes qui se touchent : un contact commence avec la première et finit avec la dernière ; les
  paires d'une forme détruite finissent avec elle, quel que soit le moment où Box2D le rapporte.
  Même disposition que les contacts 3D.
- **Jeu** : `SystemContext::physics2d` (nul sans physique) donne `raycast` (à travers les
  déclencheurs), `overlapCircle` (déclencheurs compris), `addForce`, `addTorque`, `addImpulse` et
  les contacts ; l'API des jeux passe à 16. En C#, `Physics2D.Raycast` (`RayHit2D`),
  `OverlapCircle`, `AddForce`, `AddTorque` et `AddImpulse` ; les contacts 2D suivent les 3D dans
  `Physics.Contacts` et arrivent aux mêmes `OnCollisionEnter`/`OnTriggerEnter`. Les vues C# des
  composants 2D sont générées ; `CharacterController2D.Velocity` et `Grounded` se lisent et
  s'écrivent comme les autres champs. L'amorce C# passe à 13.
- **État de jeu** : un nouvel indice de réflexion, `FieldHints::runtime`, marque les champs que le
  moteur tient pendant le jeu (vitesse et sol du personnage 2D) : vus par le code C++ et C#, ni
  sauvegardés, ni copiés, ni montrés.
- **Éditeur** : les formes 2D sont dessinées dans le plan XY avec les autres collisions (celles de
  la sélection, ou toutes) : boîtes, cercles, capsules, polygones, rectangles des tuiles, capsules
  des personnages, et une flèche vers le haut sur ce qui est à sens unique. Le menu de création
  ajoute boîte statique 2D, boîte et cercle rigides 2D, personnage 2D et zone de déclenchement 2D.
- **Bac à sable** : le jeu de plateformes passe à la physique 2D : le niveau a un
  `TilemapCollider2D`, le chevalier un `CharacterController2D` (gravité × 3, saut de 14 m/s pour
  franchir les corniches à 3 m, que le saut d'avant n'atteignait pas), les pièces sont des
  déclencheurs ramassés dans `OnTriggerEnter`, trois caisses dynamiques se poussent, et une
  plateforme cinématique (`Shuttle2D`) fait traverser l'eau. Le code de collision écrit à la main
  a disparu de `code/Platformer.cs`.

### Articulations

Jalon 65, comme les `Joint3D` et `Joint2D` de Godot :

- **Une entité à part** : une articulation est un composant sur sa propre entité, placée où les
  corps se tiennent. Elle nomme le corps A et le corps B : les entités de leur `RigidBody` (ou
  `RigidBody2D`), ou de leurs colliders. Sans corps B, A est tenu au monde. Les angles, la position
  le long d'un axe et le moteur sont ceux de A par rapport à B. Son repère est celui de son entité
  au moment où l'articulation se fait.
- **Quatre types**, en 3D (Jolt) et en 2D (Box2D) :
  - `HingeJoint` et `HingeJoint2D` : une charnière, autour de l'axe Z de l'entité (portes, roues,
    leviers). Des angles limites, et un moteur qui la tourne à une vitesse avec un couple au plus ;
    un moteur à vitesse nulle sert de frottement.
  - `SliderJoint` et `SliderJoint2D` : une glissière, le long de l'axe X de l'entité (ascenseurs,
    pistons), avec ses limites et son moteur.
  - `DistanceJoint` et `DistanceJoint2D` : deux points à distance, l'origine de l'entité sur A et
    `anchor` sur B. Rigide comme une tige, souple comme un ressort (fréquence et amortissement), ou
    corde qui empêche seulement de s'écarter davantage. La longueur 0 garde celle de départ.
  - `FixedJoint` et `FixedJoint2D` : une soudure des deux corps tels qu'ils sont.
- **Collisions** : deux corps reliés ne se heurtent pas, sauf avec *Collide Connected*. Jolt les
  écarte à la validation des contacts, Box2D de lui-même.
- **Rupture** : une force et un couple de rupture, 0 pour jamais. Au-delà, mesuré à chaque pas sur
  les impulsions de Jolt et les forces de Box2D, l'articulation se défait. Elle reste défaite, son
  champ `broken` levé, jusqu'à ce que son composant ou ses corps changent. Le C++ lit
  `PhysicsWorld::brokenJoints()` et `Physics2DWorld::brokenJoints()` (l'articulation et ses deux
  corps). Le C# a `Physics.BrokenJoints` et `OnJointBreak(joint)`, appelé sur l'entité de
  l'articulation et sur ses deux corps.
- **Vie** : une articulation se fait dès que ses corps existent, et se refait quand son composant
  ou ses corps changent (un corps reconstruit l'emporte avec lui). En Box2D, un corps statique sans
  forme tient le rôle du monde.
- **Éditeur** :
  - les huit composants dans la fenêtre de création (*Physique* et *Physique 2D*), avec l'icône
    d'un maillon ;
  - dans la vue, toujours, le point d'attache, l'axe et l'arc des limites d'une charnière, la
    course d'une glissière, la tige d'une distance et le carré d'une soudure ;
  - une fois sélectionnée, des traits vers ses corps ; rouge une fois cassée.
- **Bac à sable** :
  - dans l'arène, une porte battante sur gonds, freinée par son moteur, que le joueur pousse ;
  - un pendule lâché de 40°, que les balles relancent ;
  - un panneau soudé en l'air qu'une balle lancée assez fort décroche ;
  - dans le jeu de plateformes, une porte de pierre suspendue que le chevalier pousse en passant.

### Navigation

- **Bibliothèque** : Recast & Detour 1.6 (zlib), par vcpkg (`recastnavigation`), derrière le module
  `Navigation` : son API publique (`devex/navigation/NavMeshBuilder.hpp`, `NavigationWorld.hpp`)
  ne montre aucun type de Recast ou de Detour. Recast cuit le maillage, Detour y cherche les
  chemins, DetourTileCache le reconstruit autour des obstacles et DetourCrowd fait marcher les
  agents en foule, comme le *NavMesh* d'Unity ou le *NavigationServer* de Godot.
- **Composants** (module `Scene`) : `NavMeshSurface` porte l'asset cuit (`nav_mesh`) et les
  réglages de la cuisson : rayon, hauteur, marche et pente maximales de l'agent (0,4 m, 1,8 m,
  0,4 m, 45°), taille des cellules (0,2 m) et hauteur des cellules (0,1 m), côté des tuiles en
  cellules (48). `NavMeshAgent` : vitesse, accélération, vitesse de rotation, rayon, hauteur,
  distance d'arrêt, qualité d'évitement (`none` à `high`) et `velocity`, l'état du jeu
  (`FieldHints::runtime`). `NavMeshObstacle` : boîte ou cylindre, taille et centre dans l'espace
  de son entité, dont il suit l'échelle.
- **Ce qui est cuit** : les colliders qui ne bougent pas, sans `RigidBody` ou sous un `RigidBody`
  statique, ni déclencheurs ni personnages ; boîtes et maillages exacts (`MeshCollider`, par son
  maillage), sphères, capsules et cylindres à 12 côtés, triangles tournés vers l'extérieur. Ce que
  le joueur heurte est ce que les agents contournent.
- **Terrains** : ceux dont `collision` est activé, depuis leurs cartes de hauteurs et de trous
  courantes, y compris la sculpture pas encore enregistrée dans l'éditeur. Ils partent de leur
  position mondiale vers +X et +Z sur `Terrain.size`, sans leur rotation ni leur échelle, comme
  le rendu et la physique. La diagonale de chaque cellule et les triangles retirés autour d'un
  échantillon troué suivent Jolt. La surcharge `bakeNavMesh(scene, meshes, terrains, settings)`
  garde les colliders et les terrains dans le même champ de hauteur ; elle ne développe que
  deux lignes d'échantillons à la fois, sur la portion couverte par la tuile et sa bordure,
  sans maillage global du terrain, même en résolution 4097².
- **Cuisson** : par tuiles de Recast (hauteur de champ, surfaces praticables, filtres des
  obstacles bas, des corniches et des passages trop bas, érosion du rayon de l'agent), jusqu'aux
  **couches** de chaque tuile, compressées par zstd, que l'asset garde avec les réglages et les
  bornes. Au chargement, DetourTileCache fait des couches le maillage de polygones de chaque tuile
  (bits de tuiles et de polygones calculés au plus juste) ; un obstacle ne reconstruit que les
  tuiles qu'il touche. Les couches conservent les hauteurs à l'intérieur des polygones : un
  champ compact reconstruit depuis chaque couche permet à Recast de refaire le détail des
  hauteurs au chargement et après le découpage par un obstacle. Les agents, les requêtes et
  les arêtes dessinées suivent ainsi les bosses à l'intérieur des contours simplifiés.
  Aucun changement du format `.dvxnavmesh` ni de l'API des jeux.
- **Asset** : `.dvxnavmesh`, un fichier binaire écrit par l'éditeur à côté de la scène (importeur
  `navmesh`, type `NavMesh`) : un maillage qu'on régénère, pas un fichier qu'on écrit à la main.
  L'importeur le lit, le vérifie et le garde tel quel ; l'export le copie comme les autres.
- **Monde** (`NavigationWorld`, un par scène jouée, créé avec la physique) : il marche le maillage
  de la première `NavMeshSurface` qui en a un (un avertissement s'il y en a d'autres) ; le maillage
  suit son asset (recuit : les agents repartent sur le nouveau). Chaque frame, après les systèmes
  Update et la mise à jour des transformées : les obstacles déplacés de plus de 10 cm ou tournés de
  plus de 0,05 rad sont redécoupés (boîtes tournées autour de Y seulement) ; les agents
  apparaissent, changent de réglages et partent avec leurs composants ; un agent que le jeu a
  déplacé repart de là (téléportation) ; la foule avance, puis chaque agent écrit sa position
  (par son `Transform`, sous son parent), sa vitesse, et se tourne vers où il va, debout autour de
  Y, à sa vitesse de rotation. Un agent arrive quand il est à sa distance d'arrêt, à plat.
  256 agents et 256 obstacles au plus ; quatre qualités d'évitement de DetourCrowd, `none` sans
  évitement ni séparation.
- **Jeu** : `SystemContext::navigation` (nul sans navigation) donne `setDestination` (au point du
  maillage le plus proche, avant même que l'agent marche), `stop`, `hasDestination`,
  `remainingDistance`, `path` (les coins devant l'agent), `findPath`, `samplePosition` et `raycast`
  le long du maillage ; l'API des jeux passe à 18. En C#, la classe `Navigation` :
  `SetDestination`, `Stop`, `HasDestination`, `RemainingDistance`, `FindPath` (tableau de `Vec3`),
  `SamplePosition` et `Raycast` (`out` position et normale) ; les vues des trois composants sont
  générées. L'amorce C# passe à 15.
- **Éditeur** : sous la `NavMeshSurface` de l'inspecteur, ce que le maillage contient (polygones,
  tuiles, triangles de départ), un avertissement quand les réglages ont changé depuis la cuisson,
  **Bake** et **Clear**. Bake cuit la scène ouverte (enregistrée, dans `assets/`), écrit
  `<scène>.dvxnavmesh` à côté d'elle (`<scène> <entité>` s'il y a plusieurs surfaces), attend son
  import puis pose l'asset dans le champ par une commande annulable, et dit le temps, les tuiles,
  les couches et la taille. La vue dessine le maillage (bords en cyan, arêtes intérieures
  estompées) de la surface sélectionnée, ou de toutes avec les collisions ; les agents en
  cylindres, les obstacles en contours, et pendant le jeu les chemins des agents. Le menu de
  création ajoute une surface et un agent.
- **Bac à sable** : dans l'arène, le robot patrouille par son `NavMeshAgent` (le code ne donne plus
  que ses destinations ; sa machine à états mélange la marche par la vitesse réelle de l'agent),
  deux drones suivent le joueur (`code/Follower.cs`) en se contournant, la porte fermée et les
  caisses (le préfab) découpent le maillage pendant qu'elles bougent. Un second robot, instance
  du préfab `assets/prefabs/robot.dvxscene`, monte et redescend la colline à l'est de l'arène,
  de (26, 0, 6) vers (54, 8, 6) ; le maillage livré est recuit avec le terrain.

### Culling et ombres locales

- **Boîtes englobantes** : l'import cuit dans le maillage la boîte qui tient tous ses sommets
  (version 4 de sa disposition, donc les projets se réimportent d'eux-mêmes). Un maillage construit
  par le code, ou importé avant, est mesuré quand il arrive sur le GPU. Chaque instance transforme
  cette boîte par sa matrice, en gardant la boîte des huit coins déplacés.
- **Tronc de vue** : `render::Frustum` lit les six plans d'une matrice de vue et projection, et
  répond si une boîte peut être vue. Un plan que la projection laisse indéfini, comme le plan
  lointain d'une projection infinie, revient vide et laisse tout passer ; une boîte jamais mesurée
  passe aussi, pour qu'un maillage ne disparaisse jamais par accident. C'est du calcul pur, donc
  c'est testé sans GPU.
- **Ce qui est testé** : la prépasse, l'ombrage, les surfaces transparentes et chaque vue d'ombre
  n'envoient que ce que leur vue garde. Une cascade ne teste que ses quatre côtés : ce qui est
  au-dessus d'elle, entre le soleil et le sol, projette toujours dedans. La sélection et le picking
  regardent la scène entière, puisqu'ils répondent sur un pixel plutôt que sur une image. Le
  panneau *Statistics* montre le nombre d'instances écartées.
- **Maillages animés** : le chemin standard en compute mesure la boîte des sommets déformés
  (jalon 88). Le chemin de repli CPU conserve la boîte de repos agrandie de moitié ; un bras levé
  très haut peut encore sortir de cette approximation.
- **Ombres locales** : `PointLight::castShadows` et `SpotLight::castShadows` les demandent. Chaque
  frame, les lumières qui en veulent et que la caméra peut voir sont classées par puissance divisée
  par le carré de leur distance ; les plus importantes reçoivent une tuile de 1024², les autres de
  512², dans un atlas `D32` de 4096². Un spot prend une tuile, une lumière ponctuelle six, une par
  face du cube autour d'elle. Une lumière qui ne tient plus garde sa lumière et perd son ombre.
- **Vues** : chaque tuile porte sa matrice et sa place dans l'atlas (`ShadowView`), que le shader
  lit par l'indice que la lumière garde (`firstShadowView`, -1 quand elle n'en a pas). Une lumière
  ponctuelle choisit la face de son cube d'après la direction vers la surface. Le filtrage est le
  même que celui des cascades, trois par trois, avec les taps bornés à l'intérieur de la tuile pour
  qu'une ombre ne bave pas sur sa voisine.
- **Bac à sable** : la première lampe de la scène `sandbox` projette tout autour d'elle et le
  projecteur dans son cône ; la nuit (touche N), les caisses et les cubes portent leur ombre.
- **Ombres gardées** (jalon 79) : mesurées dans l'éditeur sur l'arène (Iris Xe, 1600×900), les
  ombres prenaient 9 ms des 14 ms de GPU d'une frame, redessinées alors que rien ne bougeait.
  L'image principale garde maintenant ses cascades et son atlas dans des images à elle d'une frame
  à l'autre, et ne les redessine que si ce dont elles sont faites change : une clé hache les
  instances (maillage, sous-maillage, matériau, transformation, os), les matrices des os et la
  version des matériaux, plus les matrices des cascades (qui suivent la caméra) ou les vues de
  l'atlas (qui n'en dépendent pas). L'éditeur au repos passe à 5,5 ms de GPU ; quand seule la
  caméra bouge, l'atlas reste gardé. Un shader du projet pouvant bouger ses sommets avec `TIME`,
  ses ombres sont redessinées à chaque frame, et les vues des outils (autres caméras, cuissons)
  dessinent toujours les leurs. `RendererStats::keptShadowPasses` dit ce que la frame a gardé.
- **Culling sur GPU** (jalon 85) : mesuré sur une scène de 20 000 objets (3 maillages, 8
  matériaux, 256 lumières, Iris Xe en Release), le CPU passait 17 à 28 ms selon l'état de la
  machine à enregistrer près de 40 000 draw calls, un par instance et par passe, pendant que le GPU
  attendait. Les instances que les matériaux standard dessinent opaques ou découpées sont
  maintenant confiées au GPU : le CPU les range en **lots** (même sous-maillage, même matériau) et
  copie chaque frame un `GpuInstance` par instance (matrices de cette frame et de la précédente,
  boîte du maillage, objet, lot) avec les **vues** de la frame : la caméra (six plans), chaque
  cascade dessinée (ses quatre côtés), chaque vue de l'atlas dessinée (six plans) et le picking
  demandé (aucun plan, il regarde tout). Une passe compute (`shaders/cull.slang`, passe *Culling*
  du graphe) teste la boîte de chaque instance dans chaque vue, comme `Frustum` sur le CPU, et
  ajoute celles qui y sont au dessin indirect de leur lot dans cette vue (`instanceCount`
  incrémenté atomiquement) en écrivant leur indice dans les places de la vue. Chaque passe dessine
  alors un `vkCmdDrawIndexedIndirect` par lot ; le vertex shader (`shaders/instanced.slang`) lit
  l'instance par `SV_VulkanInstanceID`, qui compte depuis `firstInstance`, et calcule le reste avec
  les mêmes fonctions que les dessins d'une instance (module `shaders/geometry.slang`) : l'image
  est identique au pixel près. Le matériau d'un lot est une constante de son dessin : un matériau
  par fragment rendait ses lectures et l'indexation de ses textures non uniformes, ce qui coûtait
  près de 3 ms de GPU sur l'Iris Xe (prépasse et ombrage).
- **Ce qui reste au CPU** : les matériaux d'un shader du projet (leurs pipelines et leurs uniforms
  d'instance), les surfaces transparentes (triées) et le masque de la
  sélection. Les passes du CPU ne parcourent plus que ces instances-là ; les positions de la frame
  précédente sont gardées dans l'ordre de la scène plutôt que dans une table refaite chaque frame.
  `RendererStats::culledInstances` ne compte que ce que le CPU a écarté.
- **Résultat** (détail dans [performances.md](performances.md)) : le CPU passe de 16,6 à 2,4 ms
  par frame (48 draw calls). Sur l'Iris Xe, le GPU met déjà environ 17 ms à dessiner cette scène :
  la frame passe de 17,4 à 17,2 ms quand le CPU est rapide, et de 24,6 à 18,3 ms quand il l'est
  moins ; elle est maintenant limitée par le GPU. La prépasse y perd 0,7 ms, l'ordre des dessins n'étant plus celui des instances (des
  lots entiers plutôt que du plus proche au plus loin) ; le jalon 87 ajoute l'occlusion pour les
  scènes où les objets se cachent. Sur
  un GPU dédié, bien plus rapide que l'Iris Xe, c'était le CPU qui limitait de loin.
  `devex_render_tests "Renderer stress benchmark"` (caché, en Release) imprime ces mesures ;
  `DEVEX_GPU_CULLING=0` le fait culler par le CPU, `DEVEX_STRESS_OBJECTS` et `DEVEX_STRESS_LIGHTS`
  changent la scène. `RendererConfig::gpuCulling` permet de s'en passer.
- **Occlusion GPU** (jalon 87) : deux phases sur la **profondeur courante**. Chaque contexte de
  frame garde, par identifiant d'objet et sous-maillage, la liste des instances cachées de sa
  dernière frame terminée. Cette liste sert seulement à choisir la première prépasse : les
  instances présumées visibles, les nouvelles et celles sans identifiant y dessinent leur pose
  courante, avec les objets restés au CPU et les terrains. L'ancien résultat ne peut donc jamais
  faire disparaître un objet à lui seul.
- **Pyramide et récupération** : `shaders/depth_reduce.slang` réduit la profondeur par blocs de
  2 × 2 jusqu'à un texel, dans un buffer de niveaux contigus, en prenant la valeur la plus éloignée
  (minimum en reverse-Z). Les dimensions impaires sont arrondies vers le haut. La passe
  `shaders/occlusion.slang` projette les huit coins de la boîte mondiale conservative, élargit sa
  couverture d'un pixel et teste au plus quatre texels d'un niveau qui la couvre. Les boîtes qui
  traversent l'œil ou un plan de projection, les profondeurs invalides et les cas incertains sont
  gardés. Un objet n'est caché que si sa profondeur la plus proche, avec une marge, est derrière
  toute cette région. La liste indirecte de la caméra est alors reconstruite ; les objets absents
  de la première prépasse mais visibles maintenant dessinent une seconde prépasse qui charge la
  profondeur, les normales et le mouvement existants. L'ombrage utilise la liste finale.
- **Portée et mesures** : seulement les instances opaques ou découpées du chemin GPU standard,
  dès huit instances éligibles (`RendererConfig::gpuOcclusion`, activé par défaut). Les objets
  transparents et les shaders du projet gardent leur chemin CPU. Leurs surfaces
  opaques et les terrains peuvent néanmoins masquer les instances standard. Les ombres et le
  picking gardent leurs propres listes de frustum. Chaque vue supplémentaire a sa propre
  visibilité. Les états GPU sont copiés vers un buffer lisible par le CPU, invalidé et lu après la
  fence habituelle du contexte, sans attendre une frame exprès. `RendererStats::gpuInstancesTested`,
  `gpuFrustumCulled` et `gpuOccludedInstances`, repris dans *Statistics*, comptent les instances
  standard de la caméra principale d'une frame terminée ; `culledInstances` garde son ancien sens
  (instances écartées par le CPU, toutes passes confondues). API des jeux 30.
- **Vérification et démo** : les images avec et sans occlusion sont comparées sur les frames où
  un mur s'écarte, un objet avance, la caméra change brusquement, l'ordre des instances change,
  le viewport est redimensionné et une vue supplémentaire s'ouvre. Perspectives et orthographiques,
  murs opaques, découpés et transparents, validation Vulkan active. Le sandbox contient
  `assets/scenes/occlusion.dvxscene` : trois écrans et 120 cubes. En Play, WASD déplace la caméra,
  la souris l'oriente après capture, Espace monte, Ctrl gauche descend et Maj gauche accélère ;
  les compteurs de *Statistics* montrent ce que les écrans cachent. Le générateur accepte
  `--occlusion-only`. Les temps et commandes sont dans [performances.md](performances.md).
- **Skinning compute** (jalons 88–89) : les maillages standard opaques ou découpés animés par os
  rejoignent les lots GPU. La passe *Skinning* précède le culling : un groupe de 64 threads par pose
  déforme les sommets avec les mêmes mélanges d'os que les vertex shaders et réduit leurs positions
  pour mesurer une boîte mondiale de la **pose courante**. Cette boîte remplace l'approximation de
  la pose de repos dans les frustums et l'occlusion. Les sous-maillages d'un même objet partagent
  leur résultat si leurs os, transformations et historique concordent ; les dessins anonymes ou
  incompatibles gardent des préparations séparées. Les positions homogènes, normales par cofacteur
  et tangentes conservent les échelles non uniformes, miroirs et sommets sans poids du chemin
  d'origine. Les positions précédentes suivent aussi les os précédents, même si leur rangement
  dans le buffer ou l'ordre des instances change.
- **Poses utiles** : des boîtes des sommets influencés par chaque os sont construites à l'arrivée
  du maillage, avec une boîte séparée pour les sommets sans poids. Leur union transformée borne
  ensuite chaque pose avant de déformer ses sommets. Une pose extérieure à la caméra et à toutes
  les vues d'ombres redessinées est écartée ; une ombre hors écran reste conservée. Le picking
  garde toutes les poses. Poids signés, matrices non affines ou limites incertaines empêchent ce
  rejet. La boîte exacte de la pose reste mesurée sur le GPU pour le culling fin et l'occlusion.
- **Réutilisation et coût** : chaque sommet préparé occupe 64 octets (deux positions, normale,
  tangente) ; la pose est réutilisée dans les prépasses, les cascades et ombres locales,
  l'ombrage et le picking, puis entre les caméras de la même frame si ses données et son historique
  concordent. Les dessins anonymes restent séparés. Les pages sont communes aux vues d'un contexte
  de frame et protégées par la fence de sa dernière soumission, même après un échec d'acquisition
  de la fenêtre principale ; aucune page déjà soumise n'est réallouée dans la frame.
  Les sorties grandissent de 12,5 % (arrondies à 64 Kio), sont réduites après 30 utilisations sous
  la moitié de leur capacité et libérées après 120 frames sans utilisation. Les barrières couvrent
  l'import, la préparation et les lectures compute/vertex, y compris dans les vues suivantes.
  Les animations, scripts et matrices d'os restent évalués sur le CPU. Le calcul des boîtes ajoute
  du travail CPU ; ce travail et cette mémoire peuvent coûter plus que le skinning
  par dessin pour de petits nombres de sommets ou de personnages : `RendererConfig::gpuSkinning`
  désactive ce chemin (actif par défaut avec le culling GPU disponible). Les matériaux transparents,
  shaders des projets et contours de sélection gardent leur chemin par dessin.
- **Compteurs et démo** : `RendererStats::gpuSkinnedPoses` et `gpuSkinnedVertices` décrivent les
  poses uniques et sommets préparés pour toutes les vues de la frame courante, sans readback GPU.
  `gpuSkinningCulledPoses` et `gpuSkinningReusedPoses` comptent les poses par vue écartées ou
  réutilisées, sans recompter les sous-maillages ; `gpuSkinningBytes` compte les sorties et limites
  réservées dans tous les contextes, sans les matrices d'os et jobs. *Statistics* affiche ces
  valeurs à côté de la visibilité de la dernière frame terminée.
  Les tests comparent le chemin d'origine, le culling GPU sans skinning compute, puis le chemin
  complet : sous-maillages, poids nuls, échelles miroirs et non uniformes, murs qui s'écartent,
  caméra, déplacement d'os, changement de leur rangement, picking, ombres locales, contour,
  anticrénelage temporel, redimensionnement et deuxième vue. Le sandbox ajoute
  `assets/scenes/skinning.dvxscene` (96 robots qui marchent sur place derrière un écran, caméra libre),
  générable avec `--skinning-only`. Benchmark : `DEVEX_STRESS_SKINNED=1` (2 000 poses par défaut),
  `DEVEX_GPU_SKINNING=0` pour comparer, `DEVEX_STRESS_VIEWS=0..4` pour les caméras supplémentaires,
  `DEVEX_STRESS_OFFSCREEN=0..100` pour le pourcentage placé derrière elles, et les mêmes options
  d'occlusion et présentation. API 32.
- **Mémoire visible par le CPU** : les buffers que le CPU écrit chaque frame pour le GPU sont
  alloués en écriture séquentielle (`VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT`), ce
  qui permet à VMA de les mettre en mémoire vidéo quand le CPU peut y écrire (Resizable BAR des
  cartes dédiées) ; seuls ceux que le CPU relit (picking, captures, luminance mesurée) gardent une
  mémoire en cache côté CPU (`BufferConfig::hostReads`). Avant, tous étaient en mémoire système,
  que le GPU d'une carte dédiée lit à travers le PCIe. Sur l'Iris Xe, dont la mémoire est partagée,
  rien ne change.
### Niveaux de détail des maillages

Au jalon 90, les modèles glTF, FBX et OBJ produisent des niveaux simplifiés via
[meshoptimizer](https://github.com/zeux/meshoptimizer) 1.2. L'option d'import `generate_lods`,
active par défaut et montrée dans l'inspecteur du modèle, vise trois niveaux à 50, 25 et 12,5 % des
triangles ; les contraintes de bordures ou d'attributs peuvent arrêter la réduction plus tôt.
La sphère intégrée en possède aussi. Les matériaux restent dans le même ordre ; les indices et
sommets de chaque niveau sont compactés, avec UV, normales, tangentes et skin des sommets retenus.
Les limites des matériaux et changements de palettes de joints sont verrouillés ; les poids
participent à l'erreur. Les poids signés conservent leur maillage original. La palette et les
matrices d'os restent identiques. Le format mesh passe à 5, déclenchant le réimport des caches.

Chaque caméra choisit son niveau selon l'erreur objet rapportée, son échelle (celle des os pour
un mesh animé), la profondeur de sa boîte et la résolution de la vue. Une orthographique dépend
de son zoom et de sa résolution, pas de la distance. `RendererConfig::meshLodError` donne le budget
en pixels (1 par défaut), multiplié par `lod_bias` de chaque renderer ; 0 force le détail complet.
L'hystérésis de 10 % garde le choix précédent près d'un seuil, pour les instances identifiées.
L'estimation d'échelle reste stable quand l'objet tourne dans le monde, y compris près d'un seuil.
Ce budget reste un critère de simplification : les déformations extrêmes peuvent amplifier une
différence, et le biais par objet permet de garder la qualité nécessaire.

Le choix s'applique à toutes les passes de la vue, y compris ombres, sélection et picking ; les
shaders spatiaux des projets conservent leur géométrie originale. Les vues peuvent choisir des
niveaux différents : leur cache de poses distingue alors les maillages. Les buffers des niveaux
appartiennent au mesh original et sont retirés avec lui, après les frames qui les lisent.
La physique et la navigation continuent d'utiliser le mesh original. Les niveaux supplémentaires
occupent du disque et des buffers ; ils réduisent la géométrie parcourue et les sorties de skinning
quand une vue les emploie. Statistics montre les instances utilisant un niveau et les triangles
potentiellement évités avant visibilité, ainsi que les poses d'animation calculées ou tenues.

Le sandbox contient `assets/scenes/lods.dvxscene` : 16 robots animés avec LOD de fréquence et
32 sphères à plusieurs distances, caméra libre et compteurs dans Statistics. Le générateur accepte
`--lods-only`. Les tests vérifient données, skin, formats, images, ombres, picking, TAA, plusieurs
caméras, orthographiques, hystérésis, temps, événements, transitions et root motion. Mesures et
commandes dans [performances.md](performances.md) ; API des jeux 33.

### Sondes de réflexion

- **Composant** : `ReflectionProbe`, comme celui de Godot : une boîte (`size`, centrée sur l'entité
  et tournée avec elle, agrandie par son échelle), un point de capture (`capture_offset`), une
  distance de fondu vers ses bords, une intensité, la **correction de parallaxe** par la boîte
  (`box_projection`, pour une pièce ; sans elle, les reflets semblent infiniment loin), une
  résolution de 128, 256 ou 512 pixels par face, et la capture cuite (`capture`).
- **Asset** : `.dvxprobe` (type `ReflectionProbe`, importeur `reflection_probe`), écrit par l'éditeur
  à côté de la scène et pris tel quel comme sa version cuite, comme le maillage de navigation : les
  six faces dans l'ordre des cubemaps de Vulkan, en demi-flottants, avec une échelle en puissance de
  deux qui garde un soleil très brillant dans leur plage (la lumière en nits est la valeur divisée par
  l'échelle). Les faces brutes plutôt que préfiltrées : le préfiltrage se fait au chargement.
- **Cuisson** : *Bake* (la sonde) et *Bake All* (toutes celles de la scène) dans l'inspecteur, en
  édition seulement, scène enregistrée. Chaque sonde est capturée par six **vues radiance** du
  renderer (`RenderView::radiance`, celles du jalon 73), à 90 degrés depuis son point de capture,
  sans anticrénelage, occlusion ni bloom, et sans les sondes elles-mêmes : un seul rebond, et un
  résultat qui ne dépend pas de la cuisson d'avant. La capture d'une vue radiance renvoie la lumière
  en nits (`CapturedImage::radiance`), lue dans l'image HDR de la scène avant le tonemapping, puis
  divisée par l'exposition. Les faces sont dessinées à l'exposition de la vue de l'éditeur : ce qui
  brille à l'écran brille autant dans les reflets (l'émission des matériaux est relative à
  l'exposition). Un appareil qui regarde une face la voit en miroir de gauche à droite, ce que la
  cuisson rétablit (`render::cubeFaceView`, `cubeFaceDirection`, vérifiés sans GPU). Les vues sont
  dessinées une fois, et le renderer rend les captures d'une vue même quand elle ne l'est plus (il
  les lisait seulement quand la vue était redessinée à la même place) ; la cuisson attend que les maillages et
  textures de la scène soient sur le GPU, sans quoi les vues les laisseraient de côté. Les fichiers
  écrits, la base est rafraîchie, puis toutes les sondes sont pointées vers leur capture en une seule
  étape d'annulation. Les captures passent de l'application aux outils
  (`ToolsOverlay::receiveCaptures`) avant les miniatures des sauvegardes.
- **Rendu** : au chargement, l'`AssetManager` donne la capture au renderer, qui copie les faces,
  en fait les mips par blit puis la préfiltre en GGX pour six rugosités, comme le ciel
  (`EnvironmentBaker::bakeProbe`), dans un tableau de 64 cubemaps du set global (binding 9). Chaque
  image, les sondes que la caméra peut voir sont envoyées, les plus petites d'abord, 32 au plus
  (`GpuSceneData::reflectionProbes`). Le shader parcourt la liste : dans une boîte, avec son fondu, il
  lit la sonde dans la direction corrigée par la boîte, et laisse aux suivantes et au ciel ce qu'elle
  ne couvre pas. Seuls les reflets changent ; la lumière diffuse vient des volumes d'irradiance
  (ci-dessous) ou du ciel. Une boucle dont chaque pixel sortait à son heure (dès sa réflexion
  couverte) faisait lire les cubes de travers à lavapipe : la boucle parcourt toute la liste pour
  tous les pixels, et saute les sondes une fois la réflexion couverte. Les shaders des projets sont réimportés (importeurs `shader` et
  `shader_graph` en version 2), l'API des jeux passe à 22.
- **Bac à sable** : la *Mirror room*, dans le coin nord-ouest de l'arène, a un sol poli, un mur
  rouge, une boule dorée, une lampe au plafond et une ouverture au sud ; sa sonde couvre la pièce.

### Volumes d'irradiance

- **Composant** : `LightProbeVolume`, comme les *Adaptive Probe Volumes* d'Unity : une boîte tournée
  avec son entité, un espacement entre sondes (la boîte en prend autant qu'il en tient, deux au
  moins et 64 au plus par axe, 16 384 en tout), une distance de fondu, une intensité, un nombre de
  rebonds (1 à 4) et la lumière cuite (`irradiance`). La grille va d'un coin de la boîte à l'autre :
  une boîte un peu en retrait des murs garde ses sondes dans la pièce.
- **Asset** : `.dvxirradiance` (type `IrradianceVolume`, importeur `irradiance_volume`), écrit par
  l'éditeur à côté de la scène et pris tel quel : la grille et, pour chaque sonde, l'éclairement en
  **harmoniques sphériques d'ordre 2** (neuf coefficients de rouge, vert et bleu, en flottants),
  déjà convolué par le lobe en cosinus et divisé par pi, comme l'irradiance du ciel est gardée
  (`render::projectIrradiance`, `evaluateIrradiance`, testés sans GPU : un ciel uniforme rend partout
  sa valeur, un ciel par-dessus éclaire le dessus et presque pas le dessous).
- **Cuisson** : *Bake* dans l'inspecteur d'un volume cuit tous ceux de la scène. Chaque sonde est
  capturée par six vues radiance de 16 pixels, trois sondes par image sur un jeu fixe de vues (le
  renderer en garde 24), puis projetée en harmoniques sur le CPU. Une fois toutes les sondes d'un
  passage faites, leur lumière part sur le GPU, et le passage suivant les voit : la lumière
  rebondit autant de fois que les volumes le demandent. Pendant la cuisson, les volumes de la scène
  sont remplacés par ceux du passage précédent (aucun au premier), et l'éditeur reste animé. Les
  fichiers écrits, les volumes pointent vers leur lumière en une seule étape d'annulation. Les vues
  radiance gardent les volumes (pas les sondes de réflexion) : une sonde de réflexion cuite après
  un volume reflète la lumière qui a rebondi.
- **Rendu** : `Renderer::createIrradianceVolume` copie les coefficients dans un buffer lu par
  adresse, sept groupes de quatre nombres par sonde. Chaque image, les volumes que la caméra peut
  voir sont envoyés, les plus petits d'abord, 16 au plus (`GpuSceneData::irradianceVolumes`). Dans
  une boîte, le shader mêle les huit sondes autour de la surface : lue un peu au-dessus d'elle le
  long de sa normale (0,3 cellule), pondérée en trilinéaire, et moins par les sondes qui se
  trouvent derrière elle, qui peuvent être de l'autre côté d'un mur (`(cos + 1)² / 4 + 0,05`). Ce que
  les volumes ne couvrent pas vient du ciel. Là où un volume assombrit la lumière ambiante sans
  qu'une sonde de réflexion couvre la surface, le reflet du ciel s'assombrit d'autant : une pièce
  fermée ne reflète pas un ciel éclatant. Les shaders des projets en profitent sans réimport de
  plus (ils l'ont été au jalon 75).
- **Bac à sable** : la salle aux miroirs a un volume de 9 × 5 × 9 sondes à deux rebonds, en retrait
  de ses murs ; à cuire avant sa sonde de réflexion.

### Atmosphère et brouillard

- **Modèle** : celui de Hillaire (*A Scalable and Production Ready Sky and Atmosphere Rendering
  Technique*, 2020), comme le `SkyAtmosphere` d'Unreal : l'air d'une planète (rayon et hauteur en
  kilomètres, Terre par défaut, le sol de la scène à la surface) diffuse la lumière du soleil par ses
  molécules (Rayleigh : ciel bleu, couchers rouges), ses aérosols (Mie, phase de Cornette-Shanks :
  halo autour du soleil) et l'ozone l'absorbe, chacun s'amincissant avec l'altitude. Le calcul tient
  dans de petites tables remplies sur le GPU par `shaders/atmosphere.slang` : la **transmittance**
  (256 × 64, paramétrée comme Bruneton) et la **diffusion multiple** (32 × 32, l'ordre deux sur 64
  directions sommé en série géométrique) quand l'air change ; la **table du ciel** autour de la
  caméra (192 × 108, plus fine vers le soleil et vers l'horizon, le sol éclairé de la planète sous
  l'horizon) et la **brume** en 32 tranches de distance de la vue (32 × 32 × 32, jusqu'à 32 km)
  quand la caméra ou le soleil bougent ; rien quand rien ne bouge. Valeurs mesurées en nits par une
  vue radiance : zénith de midi (1 100, 2 200, 4 700) sous un soleil de 100 000 lux.
- **Composants** : `Atmosphere` remplace le ciel de l'`Environment` (texture ou shader) ; ses
  champs sont ceux du modèle, plus le disque du soleil (diamètre, éclat), un facteur de brume
  (`aerial_perspective`, pour une scène plus petite que le monde qu'elle montre) et une intensité.
  `DirectionalLight::follow_atmosphere` (vrai par défaut) fait passer le soleil par l'air jusqu'à la
  caméra : la transmittance, calculée aussi sur le CPU (`render::atmosphereTransmittance`, testée
  sans GPU), le teinte et l'affaiblit ; son éclairement est alors celui d'au-dessus de l'air.
- **Lumière du ciel** : recuire les cubemaps de l'IBL à chaque mouvement du soleil coûterait trop.
  L'atmosphère remplit donc ses propres cartes dans la frame, quand le soleil ou l'altitude de la
  caméra changent : le ciel en cubemap de 64², préfiltré GGX sur cinq niveaux de rugosité, et son
  irradiance en 16². Elles prennent la place de celles de l'environnement (liées en layout général)
  : sondes, volumes, matériaux et shaders des projets continuent tels quels.
- **Brouillard** : `Fog`, comme celui de hauteur de Godot et d'Unreal : densité par mètre à une
  hauteur, qui décroît d'un facteur e tous les `falloff` mètres au-dessus, intégrée analytiquement
  le long du rayon ; distance de départ, opacité maximale, éclat autour du soleil (phase de
  Henyey-Greenstein). Il est éclairé par le ciel (son irradiance) et le soleil traversant l'air, et
  prend en partie la couleur du ciel derrière lui (`sky_blend`, comme la perspective aérienne de
  Godot) : au loin, il se fond dans l'horizon. Il voile aussi le ciel près de l'horizon.
- **Application** : les surfaces (maillages, shaders des projets, sauf ceux en mélange additif) se
  voilent de la brume de l'air puis du brouillard, après l'exposition (`applyAtmosphere`) ; le ciel
  ajoute le disque du soleil, tenu sous la limite des demi-flottants. Les importeurs de shaders
  passent à la version 3 pour recompiler ceux des projets.
- **Coût** : 0,5 ms de GPU par frame qui bouge (Iris Xe, Release), rien au repos ; environ 0,6 ms de
  plus pour la brume et le brouillard des surfaces.
- **Écrans sans sRGB** : le tonemapping encode lui-même l'image quand la cible ne le fait pas
  (`encode`), comme l'interface depuis le jalon 78 : sur une surface hors écran en UNORM, la vue 3D
  sortait aussi trop sombre.
- **Bac à sable** : l'arène a une `Atmosphere` et un léger `Fog` ; son soleil porte un `TimeOfDay`
  (code C++ du projet) : T maintenu avance l'heure, Maj+T la recule, et le ciel, la couleur de la
  lumière et la brume suivent, du midi au crépuscule. Sa course part de la direction où le soleil
  était cuit, si bien que la sonde et le volume de la salle aux miroirs restent justes à cette
  heure-là (ils ne suivent pas l'heure : il faudrait les recuire).

### Decals et brouillard volumétrique

Décidé le 3 novembre 2026, avant tout code, en suivant Godot 4. Ce qui suit est le plan ; chaque
partie le précise en l'implémentant.

- **Decals, dans les grappes** : un decal est une boîte qui projette ses textures sur ce qu'elle
  contient, le long de son -Y comme le `Decal` de Godot. Les decals sont rangés dans les mêmes
  grappes que les lumières (Forward+), et le shader de la scène les applique à la couleur, à la
  normale, à l'ORM et à l'émission de la surface **avant l'éclairage** : un decal est éclairé et
  ombré comme elle. Les textures sont lues en bindless, sans atlas, avec des dérivées prises dans
  l'espace de la boîte, pour ne pas voir les bords des mips. Ni passe ni image de plus ; seuls les
  matériaux standard les reçoivent d'abord, les shaders des projets ensuite. Écarté : les decals en
  espace écran après la prépasse, qui auraient demandé une passe et trois images de plus par frame.
- **Composant `Decal`** : taille de la boîte, textures de couleur, de normale, d'ORM et d'émission,
  part de la couleur (`albedo_mix`), teinte, énergie de l'émission, fondus en haut et en bas de la
  projection et selon l'angle de la surface (`normal_fade`), fondu à distance, couches qui le
  reçoivent.
- **Brouillard volumétrique, en froxels** : une grille 3D alignée sur la vue (de l'ordre de
  160 × 90 × 64, plus fine près de la caméra), remplie à chaque frame en compute : densité, couleur et
  émission du brouillard global et des volumes locaux, puis éclairage par le soleil avec ses
  cascades d'ombres (les rayons de lumière), par les lumières des grappes et par le ciel ; lissée
  d'une frame à l'autre (reprojection temporelle) ; intégrée de l'avant vers l'arrière. Les surfaces
  opaques et transparentes et le ciel la lisent là où `applyAtmosphere` applique déjà la brume et le
  `Fog`. Visé : environ 1 ms sur un GPU moyen. Écartés : le raymarching par pixel (plus coûteux, mal
  adapté aux transparents) et les volumes analytiques sans ombres.
- **Composants, comme Godot** : `VolumetricFog` porte les réglages globaux (densité, couleur,
  émission, anisotropie, longueur couverte, répartition des tranches, part du ciel, reprojection),
  comme la section *Volumetric Fog* de l'`Environment` de Godot ; le `Fog` de hauteur actuel reste et
  peut s'y ajouter. `FogVolume` ajoute ou retire du brouillard localement : boîte, ellipsoïde ou
  partout, densité (négative pour creuser), couleur, émission, fondu des bords.
- **Ordre** : les decals d'abord, puis le brouillard volumétrique, chacun avec ses tests, son
  inspecteur, son gizmo dans la vue et sa place dans le bac à sable. Plus tard : les shaders des
  projets pour les decals et pour les volumes de brouillard, comme les *fog shaders* de Godot.
- ✅ **Les decals, faits** (jalon 96) : `RenderWorld::decals`, extraits des `Decal` ; le renderer
  les range dans les grappes par la sphère qui passe par le coin le plus loin de leur boîte
  (`decalSphere`, `assignSpheresToClusters`, que `assignLightsToClusters` utilise aussi), en listes à
  part, et `SceneData` porte leurs adresses (`GpuDecal`, 176 octets). Dans `surfaceFragment`, le
  matériau devient une couche (`DecalLayer`) que `applyDecals` modifie avant que la `Surface` soit
  éclairée ; la couverture d'un decal est l'alpha de sa couleur multiplié par ses fondus. Les fondus
  reprennent les formules de Godot : `upper_fade` et `lower_fade` sont les exposants d'une courbe
  depuis le milieu de la boîte, `normal_fade` un `smoothstep` sur le produit scalaire ramené de 0 à 1 ;
  le fondu à distance se fait par pixel. Sans couches de rendu en 3D, un decal se pose sur toutes
  les surfaces ; les shaders des projets ne le reçoivent pas encore. L'inspecteur vient de la
  réflexion ; la vue montre sa boîte et une flèche le long de sa projection. Le bac à sable pose le
  logo de Devex sur le sol de l'arène.
- ✅ **Le brouillard volumétrique, fait** (jalon 97) : `VolumetricFogRenderer` tient trois images de
  160 × 90 en 64 couches (des tableaux 2D, le moteur n'ayant pas d'images 3D ; RGBA16F) : deux qui
  alternent pour la reprojection, et l'intégrée, liée au jeu global (liaison 13). Deux passes compute
  (`shaders/fog.slang`), dans la passe « Volumetric fog » du graphe, après les ombres et avant la
  scène : `lightFroxels` assemble la densité, la diffusion et l'émission du brouillard et des
  volumes, éclaire par le soleil à travers ses cascades, par les lumières des grappes (sans leurs
  ombres) et par le ciel (`ambient_inject`), avec la phase de Henyey-Greenstein, puis mélange avec
  la frame précédente reprojetée ; `integrateFroxels` intègre chaque colonne de l'avant vers
  l'arrière, en conservant l'énergie comme Hillaire. Les tranches suivent la distance le long de la
  vue, `length` × part^`detail_spread` ; chaque frame échantillonne une profondeur différente de
  ses froxels (suite du nombre d'or), que la reprojection moyenne. `applyAtmosphere` l'applique
  après la brume et le `Fog`, aux surfaces opaques et transparentes ; le ciel le prend selon
  `sky_affect`. Seule la vue principale en a : les vues des outils s'en passent. Les réglages
  reprennent ceux de Godot, dont le sens d'`ambient_inject` (0 par défaut) et de `sky_affect`.
  Coût mesuré : 0,21 ms de GPU sur une RTX 4060 avec 256 lumières (voir `docs/performances.md`).
  Le bac à sable voile légèrement l'arène et pose une brume autour de la pyramide de caisses.

### Transparence et post-traitements

- **Passes** : une frame dessine maintenant la **prépasse** (profondeur, mouvement et normales),
  l'**occlusion ambiante**, les **ombres**, la **scène** opaque puis le ciel, les surfaces
  **transparentes**, la mesure de luminance, l'**anticrénelage temporel**, la chaîne du **bloom**,
  le **tonemapping** avec l'étalonnage, les lignes et gizmos des outils, l'interface, enfin les
  panneaux. Le MSAA a disparu : le TAA le remplace, coûte moins cher et lisse aussi l'intérieur des
  matériaux.
- **Prépasse** : chaque instance opaque est dessinée une fois pour écrire la profondeur, le
  déplacement de ses pixels depuis la frame précédente et la normale de sa surface (pliée sur un
  octaèdre en deux nombres). L'ombrage qui suit teste la profondeur sans l'écrire : il ne calcule
  la lumière que pour la surface visible. Le coût est un dessin de plus par instance, rendu par le
  surdessin évité et par ce que la prépasse rend possible.
- **Mouvement** : le renderer garde la transformation de chaque instance et les matrices de ses os
  de la frame précédente, repérées par l'entité et le sous-maillage, et la vue et la projection
  sans jitter. Un objet qui apparaît ne bouge pas ; un personnage animé suit ses os, donc ses
  membres aussi.
- **Transparence** : un matériau en `blend` quitte la passe opaque et rejoint une passe qui les
  dessine du plus loin au plus proche, en testant la profondeur sans l'écrire, pour que deux
  surfaces transparentes se mélangent. Le tri se fait par le centre de l'instance : deux surfaces
  qui s'entrecroisent restent fausses, comme partout où l'on trie plutôt que de résoudre. Une
  surface transparente ne projette pas d'ombre, sans quoi une vitre assombrirait le sol comme un
  mur.
- **Anticrénelage temporel** : la projection est déplacée d'une fraction de pixel à chaque frame
  (suite de Halton, huit points), et la passe de résolution mélange la frame à ce que les
  précédentes ont résolu, retrouvé en suivant le mouvement de chaque pixel. L'historique est borné
  par les couleurs autour du pixel, ce qui empêche un objet qui bouge de traîner son passé ; les
  couleurs sont pondérées par leur luminance, ce qui empêche une étincelle d'entraîner tout le
  voisinage. Deux images d'historique alternent d'une frame à l'autre. Le ciel n'écrit pas de
  vitesse : sa direction est reprojetée par les matrices des deux caméras de ciel, également pour
  le fond perspectif d'une caméra orthographique. Chaque vue garde sa propre matrice précédente.
  Une vue secondaire absente à la frame précédente repart sans historique, car ses anciens pixels
  ne correspondent plus aux mouvements ni à la parité des images courantes.
  Un changement d'exposition de plus d'un quart de stop entre deux frames repart aussi sans
  historique ; l'adaptation progressive reste lissée. On ne multiplie pas globalement les anciennes
  couleurs par le rapport d'exposition : sprites et émission sont relatifs à l'exposition, tandis
  que la lumière physique ne l'est pas.
- **Occlusion ambiante** : huit points jetés dans l'hémisphère au-dessus de chaque pixel, comparés
  à la profondeur, donnent ce que la surface voit du ciel. Les points changent à chaque frame et le
  TAA fait la moyenne, ce qui suffit sans flou séparé. Le résultat ne multiplie que la lumière
  ambiante, jamais la lumière directe : c'est pour cela qu'il est calculé après la prépasse et
  avant l'ombrage. La reconstruction des positions et la projection des points suivent le jitter
  du buffer de profondeur. `worldFromSceneDepth` ajoute ce décalage avant l'inverse stable ; la
  profondeur de champ et les particules douces utilisent le même calcul. Les tables d'atmosphère,
  le picking, les contours et les outils gardent leur projection stable.
  `GpuSceneData` fait 960 octets, `TaaPushConstants` 96 ; les importeurs `shader` et `shader_graph`
  passent en version 4 pour recompiler les caches qui importent le module partagé.
- **Bloom** : l'image résolue est seuillée puis halvée cinq fois, chaque niveau filtré en treize
  points, puis rajoutée du plus petit au plus grand avec un filtre en tente. La chaîne entière est
  nommée par un seul descripteur, donc ses images restent dans la disposition générale : c'est la
  seule façon d'en lire une pendant qu'on en écrit une autre.
- **Étalonnage** : le tonemapping applique ensuite, dans l'ordre, l'aberration chromatique (au
  moment de lire l'image), la table de couleurs, la vignette et le grain. La table est une texture
  en bande de carrés, un par pas de bleu, lue entre les deux plus proches ; elle doit être importée
  **sans encodage sRGB**, sinon ses valeurs sont décodées avant d'être lues.
- **Réglages** : tout vit sur le composant `Camera`, à côté de l'exposition et du tonemapping :
  `antialiasing`, `ambient_occlusion` et son rayon, `bloom` et son seuil, `vignette`, `grain`,
  `chromatic_aberration` et `color_table`. Chaque effet s'éteint en mettant son réglage à zéro, et
  le renderer saute alors ses passes.
- **Bac à sable** : trois panneaux de verre teinté (`assets/materials/glass.dvxmat`) se croisent
  devant les sphères, et les satellites du plateau tournant brillent assez pour laisser un halo.

### Objectif, volumes et étalonnage

Jalon 81 :

- **Profondeur de champ** : physique, comme celle d'Unity (post-processing v2) et d'Unreal. La
  focale vient du champ de vision de la caméra sur un capteur plein format de 24 mm de haut ;
  l'ouverture (`aperture`, en nombre f) et la distance de mise au point (`focus_distance`, ou
  `auto_focus` : la profondeur au milieu de l'image, sur cinq points) donnent à chaque pixel son
  **cercle de confusion**, signé (devant ou derrière le plan net) et borné à un soixantième de la
  hauteur de l'image. L'image, réduite de moitié et pondérée par ce cercle, est floutée par un
  **disque de 49 points** en anneaux (le bokeh) qui garde le fond derrière les bords nets et laisse
  le premier plan déborder sur eux, lissée par un filtre en tente, puis remélangée à l'image nette :
  derrière le plan net selon le cercle du pixel, devant selon ce que le premier plan couvre.
  `depth_of_field` est un booléen sur la caméra ; un grand-angle à f/2.8 ne floute presque rien au
  loin, comme un vrai objectif.
- **Flou de mouvement** : la reconstruction de McGuire et al. (*A Reconstruction Filter for
  Plausible Motion Blur*, 2012). Le déplacement de chaque pixel pendant que l'obturateur est ouvert
  (`motion_blur` : la part de la frame, 0,5 pour un obturateur à 180°) vient du mouvement de la
  prépasse, ou pour le ciel de la rotation de la caméra. Le plus rapide de chaque tuile (de
  max(8, H/56) pixels), puis de ses voisines, donne la direction de douze échantillons par pixel,
  chacun compté jusqu'où son propre mouvement l'étale, ceux de devant sur ceux de derrière : un
  objet qui passe traîne sur le fond, le fond ne traîne pas sur lui. Le flou est borné à une tuile
  de chaque côté ; la direction des échantillons varie d'un pixel à l'autre et le TAA lisse le bruit.
- **Où** : entre l'anticrénelage et le bloom, sur l'image résolue en HDR (le bloom étale donc aussi
  le bokeh). Les images de la chaîne sont nommées par un seul descripteur, comme celles du bloom,
  dans la disposition générale. Une caméra orthographique n'a pas de profondeur de champ. La vue
  radiance (les mesures) n'en a aucune.
- **Étalonnage** : après le bloom, avant le tonemapping, comme Unity : **balance des blancs**
  (`temperature`, `tint` de -1 à 1, le blanc de référence déplacé le long du lieu des lumières du
  jour depuis D65 puis ramené, dans l'espace LMS des cônes, avec les mêmes matrices qu'Unity ;
  `render::whiteBalanceFactors` sur le CPU), **filtre de couleur** (multiplie), **contraste** (en
  log autour du gris moyen à 18 %) et **saturation** (autour de la luminance). Tout est neutre par
  défaut et ne coûte rien.
- **Volumes** : le composant `PostProcessVolume`, comme les volumes d'Unity et d'Unreal, porte ses
  propres réglages, chacun avec sa case `override_*` (exposition, bloom, vignette, grain,
  aberration chromatique, occlusion ambiante, profondeur de champ, flou de mouvement, saturation,
  contraste, filtre, balance des blancs) : les autres restent ceux de la caméra. Une boîte (`size`,
  à l'échelle de sa transformation) donne son poids (`weight`) à l'intérieur et s'efface sur
  `blend_distance` mètres autour ; un volume `global` vaut partout. Le renderer mélange les volumes
  du plus bas `priority` au plus haut, chaque réglage surchargé avançant vers celui du volume selon
  son influence là où se tient la caméra (`render::blendPostVolumes`), pour l'image principale et
  pour chaque vue. La mise au point d'un volume arrive entière dès qu'il commence à compter, sans
  glisser depuis celle, inutilisée, de la caméra.
- **Éditeur** : sa caméra garde une image nette et immobile (`RenderCamera::lensEffects`) : les
  volumes qui l'entourent l'étalonnent mais ne la floutent pas. La boîte d'un volume sélectionné et
  celle de son fondu sont tracées comme celles des sondes ; l'inspecteur range les réglages par
  effet, en sections repliables.
- **Coût** : à 930 × 500 (la vue de l'éditeur, Iris Xe, Release), environ 1,05 ms pour la
  profondeur de champ et 0,45 ms pour le flou de mouvement au repos ; rien quand ils sont éteints.
- **Bac à sable** : la caméra du joueur a un flou de mouvement de 0,4 ; un volume sur le belvédère
  (`Lookout mood`) y réchauffe et sature l'image, assombrit ses bords et met au point sur ce que le
  joueur regarde, à f/1.4, en s'effaçant sur 2 m autour.

### Terrains

Jalon 83, comme les terrains d'Unity et Terrain3D de Godot :

- **Données** : un fichier `.dvxterrain` (asset `terrain`, son propre artefact) tient les cartes
  d'un terrain sur une grille carrée d'une puissance de deux plus un échantillons de côté (33 à
  4097) : les hauteurs en mètres (flottants), la part de chacune des huit couches peintes (un octet
  chacune, 255 pour tout), les trous et la densité de l'herbe (`asset::TerrainMaps`, la hauteur et
  la normale entre les échantillons, le lancer de rayon, les pinceaux, testés sans GPU). Le
  composant `Terrain` les étend sur `size` mètres depuis la position de son entité, le long de +X
  et +Z ; sa rotation et son échelle sont ignorées, comme chez Unity.
- **Dessin** : le LOD continu de Strugar (*Continuous Distance-Dependent Level of Detail*, 2009),
  de la famille des clipmaps : une grille de 32 × 32 cellules par bloc, dont les sommets prennent leur
  hauteur dans la carte (lue sans filtrage, en quatre points, que tous les GPU ne filtrent pas en
  flottants) dans le vertex shader. Le CPU choisit les blocs d'après la distance de la caméra à leur
  boîte (les hauteurs de chaque bloc de 32 cellules, puis de leurs parents) et le tronc de vue :
  les plus fins jusqu'à trois fois leur côté, chaque niveau deux fois plus loin, le plus grossier
  partout. Un bloc dessine lui-même les quarts de ceux de ses enfants hors de leur portée (la grille
  est rangée par quarts). Les sommets impairs glissent vers les pairs à l'approche de la portée de
  leur niveau : aux joints, les deux côtés ont la même grille et aucune fente ne s'ouvre. Le terrain
  passe dans la prépasse (le sol ne bouge pas : ses pixels bougent avec la caméra), les ombres des
  cascades et des lumières locales, la scène et la sélection ; il compte dans la clé des ombres
  gardées.
- **Couches** : jusqu'à huit matériaux (couleur, textures, rugosité, normales). Ce qui n'est pas
  peint suit des règles, comme l'*auto shader* de Terrain3D : la couche de pente au-delà d'un angle,
  la couche de hauteur au-dessus d'une altitude, la couche de base ailleurs, avec un fondu. Où deux
  couches se rencontrent, les texels les plus clairs de chacune passent d'abord (le sommet des
  pierres à travers le sable). Sur les pentes, les textures sont projetées selon les trois axes
  (triplanaire, normales mêlées à la façon « UDN » de Golus) plutôt qu'étirées.
- **Herbe** : des brins de sept sommets (un triangle au loin), éparpillés sur des tuiles de 4 m autour
  de la caméra à des places qui ne dépendent que de la tuile, si bien qu'ils ne bougent pas avec
  elle ; autant poussent que la densité peinte le dit, moins vers la fin de leur distance, moins par
  tuile au loin mais plus larges. Ils ondulent au vent, de la couleur du pied à celle de la pointe,
  éclairés comme le sol ; pas dans la prépasse (ils écrivent leur profondeur dans la scène), et ils
  ne projettent pas d'ombre.
- **Collisions** : une `HeightFieldShape` de Jolt, statique, depuis les hauteurs ; les trous n'y ont
  pas de triangles (`PhysicsWorldConfig::terrains`).
- **Éditeur** : sous la carte du terrain, *Sculpt and Paint* : Raise, Lower, Smooth, Flatten, Noise,
  Paint (la couche choisie), Holes et Grass, avec la taille, la force et la douceur du pinceau. Le
  glisser applique le pinceau dans la vue, autant chaque seconde que la force le dit ; Maj fait
  l'inverse, Ctrl+clic prend la hauteur d'aplanissement, [ et ] changent la taille, Échap pose le
  pinceau. Un cercle suit le sol sous la souris. Chaque coup de pinceau est un pas d'annulation (les
  échantillons changés, avant et après) ; enregistrer la scène enregistre le terrain. *Create Data*
  écrit un sol plat à environ un échantillon par mètre à côté de la scène. L'`AssetManager` garde
  les cartes chargées, les copie dans les textures ligne à ligne à chaque changement, et ne les
  recharge pas à la réimportation tant qu'elles ont changé depuis leur enregistrement.
- **Coût** (Iris Xe, Release, vue de 930 × 500 couverte par les collines) : environ 3 ms pour le
  sol et 1,4 ms pour l'herbe.
- **Bac à sable** : des collines de 256 m entourent l'arène (`assets/terrains/hills.dvxterrain`),
  herbe en bas, roche sur les pentes, neige au-dessus de 26 m, avec de l'herbe en touffes au pied ;
  leurs textures, tirées d'un bruit qui se répète, sont dans `assets/textures/terrain`.

### Shaders des projets

Jalon 66, comme le langage de shaders de Godot, mais écrit en Slang :

- **Un fichier `.dvxshader`** commence par son type : `shader_type spatial;` (les surfaces des
  maillages), `canvas_item` (sprites et tilemaps), `particles` (les particules d'un émetteur) ou
  `sky` (le ciel). Viennent ensuite les `render_mode`, les `uniform` que les matériaux renseignent,
  les `varying` que `vertex()` passe à `fragment()`, puis les fonctions de Godot : `vertex()`,
  `fragment()`, `light()` pour `spatial`, `sky()` pour le ciel. Le corps est du Slang (`float3`,
  `lerp`, `saturate`), pas du GLSL : une idée de Godot se recopie, la syntaxe se traduit.
- **Les built-ins de Godot**, sous leurs noms : `TIME`, `VERTEX`, `NORMAL`, `UV`, `COLOR`,
  `ALBEDO`, `ALPHA`, `METALLIC`, `ROUGHNESS`, `SPECULAR`, `EMISSION`, `AO`, `NORMAL_MAP`,
  `ALPHA_SCISSOR_THRESHOLD`, `LIGHT`, `LIGHT_COLOR`, `ATTENUATION`, `DIFFUSE_LIGHT`,
  `SPECULAR_LIGHT`, `TEXTURE`, `SCREEN_UV`, `EYEDIR`, `LIGHT0_DIRECTION`, `AT_CUBEMAP_PASS`...
  Une différence assumée : dans `fragment()`, `VERTEX`, `NORMAL` et `VIEW` sont dans le **monde**,
  là où Godot les donne dans la vue ; le moteur entier éclaire dans le monde. `texture(t, uv)`
  marche aussi dans `vertex()`, au plus grand niveau de mip.
- **Uniforms** : `float`, `float2` à `float4`, `int`, `bool` et `sampler2D`, avec les indications
  de Godot : `hint_range(min, max, pas)`, `source_color` (sélecteur de couleur, linéaire comme
  toutes les couleurs du moteur), `hint_default_white`, `hint_default_black`, `hint_normal`. Les
  Un shader `spatial` lit aussi ce qui a été dessiné avant lui, avec `hint_screen_texture` et
  `hint_depth_texture` (voir « Les matériaux complets »). Les
  indications d'échantillonnage (`filter_nearest`...) sont ignorées avec un avertissement : une
  texture garde le filtre choisi à son import. Chaque uniform prend quatre nombres dans un tampon
  de paramètres que le matériau désigne.
- **Compilation à l'import** : Devex déclare les built-ins, lit les uniforms, enveloppe les
  fonctions dans les points d'entrée de chaque passe du type (scène, prépasse avec le mouvement des
  sommets animés, ombres, sélection, contour ; sprites ; particules ; ciel et sa cuisson) et passe
  le tout à `slangc`, livré avec l'éditeur dans `slang/` avec les modules `common`, `pbr`,
  `custom`, `canvas` et `particles` dans `shaders/modules/`. L'artefact garde le SPIR-V : un jeu
  exporté n'a pas besoin du compilateur. Les erreurs arrivent sur les lignes du fichier (directives
  `#line`), dans la console et dans la marge de l'éditeur de texte ; un shader qui ne compile pas
  s'importe quand même, sans code, et ses matériaux se dessinent comme le matériau par défaut.
  Une sauvegarde recompile en moins d'une seconde et la scène suit (rechargement à chaud).
- **Ce que le code décide** : un shader `spatial` qui écrit `ALPHA` (sans seuil) ou ajoute sa
  lumière rejoint les surfaces transparentes ; `discard` ou `ALPHA_SCISSOR_THRESHOLD` font tourner
  `fragment()` aussi dans la prépasse, les ombres et la sélection, pour que les trous se voient
  partout. `light()` remplace le modèle physique pour chaque lumière (soleil et lumières locales),
  par une interface Slang que `pbr` spécialise à la compilation.
- **Modes de rendu** : `unshaded`, `cull_back`, `cull_front`, `cull_disabled`, `blend_mix`,
  `blend_add`, `shadows_disabled`, `ambient_light_disabled`, `world_vertex_coords`,
  `depth_draw_opaque` pour `spatial` ; `unshaded`, `blend_mix`, `blend_add` pour `canvas_item` et
  `particles`. Un mode inconnu est une erreur à sa ligne.
- **Particules** : la simulation reste celle de l'émetteur, sur le CPU ; un shader `particles`
  dessine ses particules (`VERTEX` dans le monde, `COLOR`, `UV`, `INSTANCE_ID`). C'est l'écart
  principal avec Godot, dont les shaders de particules simulent sur le GPU (`start()` et
  `process()`, signalés par un avertissement). Les traînées gardent le dessin standard.
- **Ciel** : un shader `sky` dessine le fond et **éclaire la scène** : le renderer le dessine sur
  une image équirectangulaire, cuite ensuite comme une texture de ciel, quand le shader, ses valeurs
  ou le soleil changent (le soleil au plus deux fois par seconde). `AT_CUBEMAP_PASS` permet de
  laisser le disque du soleil hors de cette cuisson, puisque le soleil éclaire déjà.
- **Matériaux** : `.dvxmat` au format 2 nomme un `shader` et donne ses valeurs dans une section
  `[parameters]` ; celles qu'il omet gardent les défauts du shader, celles que le shader n'a plus
  sont gardées sans servir. `SpriteRenderer`, `Tilemap`, `ParticleEmitter` (champ `material`) et
  `Environment` (`sky_material`) prennent un matériau, dont le shader doit être du bon type ; un
  matériau d'un autre type laisse le dessin standard.
- **Éditeur** :
  - *Create New* propose **Material** et **Shader** (avec son type) ;
  - l'inspecteur d'un shader montre ce qu'il dessine, ses uniforms et ses erreurs, avec *Edit* et
    *New Material* ;
  - l'inspecteur d'un matériau `.dvxmat` choisit son shader (standard ou du projet) et règle ses
    valeurs, selon leurs indications : curseurs bornés, couleurs, cases, textures. Chaque
    changement est écrit et réimporté, et la scène suit ;
  - l'éditeur de texte colore les `.dvxshader` (mots-clés, types et built-ins), liste leurs
    fonctions et propose les built-ins en complétion.
- **Plan subdivisé** : le plan intégré est maintenant une grille de 32×32 cellules, pour que les
  shaders puissent en déformer les sommets (eau, drapeaux).
- **Bac à sable** : la scène `shaders.dvxscene` réunit un ciel procédural, un bassin d'eau qui
  ondule, une statue qui brûle et revient (avec son ombre trouée), une sphère toon à côté d'une
  sphère standard et un brasero aux braises qui scintillent ; dans le jeu de plateformes, l'herbe
  ondule au vent et une lueur passe sur les pièces.

### Graphes de shaders

Jalon 67, comme les shaders visuels de Godot :

- **Un asset changé en code à l'import** : un `.dvxshadergraph` s'importe comme un shader (même
  type d'asset, importeur `shader_graph`). L'importeur écrit le code d'un `.dvxshader` à partir du
  graphe et le compile comme un shader écrit à la main. Les matériaux le désignent de la même façon,
  et le renderer comme un jeu exporté n'en voient pas la différence.
- **Un graphe par fonction** : le graphe a le type d'un shader (`spatial`, `canvas_item`,
  `particles`, `sky`) et des nœuds pour chacune de ses fonctions : `vertex`, `fragment` et `light`
  pour `spatial`, `vertex` et `fragment` pour `canvas_item` et `particles`, `sky` pour le ciel.
  Chaque fonction a son nœud de sortie. Ses entrées sont les built-ins que la fonction écrit :
  *Albedo*, *Alpha*, *Metallic*, *Roughness*, *Emission*, *Normal Map*... pour un `fragment`
  `spatial`, *Diffuse Light* et *Specular Light* pour `light`. Une entrée sans lien garde la valeur
  par défaut du built-in. Un lien ne quitte pas sa fonction et ne fait jamais de boucle, et un lien
  posé sur une entrée remplace celui qu'elle avait.
- **Catalogue, l'essentiel de Godot** :
  - *Input* : les built-ins que la fonction lit (`UV`, `TIME`, `NORMAL`, `VIEW`, `VERTEX`,
    `COLOR`...) ;
  - *Constant* : *Float*, *Int*, *Bool*, *Vector2* à *Vector4*, *Color* ;
  - *Parameter* : les mêmes types et *Texture*, qui deviennent des uniforms que les matériaux
    renseignent, avec leur valeur par défaut et leurs bornes ;
  - *Math* : *Operator* et *Function* (`sin`, `abs`, `floor`...), en nombre ou en vecteur, et
    *Remap* ;
  - *Vector* : produits scalaire et vectoriel, longueur, distance, composer et décomposer ;
  - *Interpolation* : *Mix*, *Clamp*, *Step*, *Smoothstep* ;
  - *Texture* : lit une *Texture Parameter* ou la texture du sprite ;
  - *Special* : *Fresnel*, *Noise* (un bruit de valeur lisse, de 0 à 1) et *Expression*, quelques
    lignes de Slang avec leurs entrées et leurs sorties typées.
- **Types des ports** : ceux des uniforms (`float`, `int`, `bool`, `vec2` à `vec4`), chacun avec
  sa couleur. Un lien entre deux types les convertit comme Godot : un nombre remplit un vecteur,
  un vecteur plus long est tronqué, un plus court complété (avec un alpha de 1). Une entrée sans
  lien prend la valeur que le nœud lui donne.
- **Code produit** : chaque sortie de nœud devient une constante locale (`n12_0`), chaque
  paramètre un `uniform`, et le bruit ajoute ses fonctions. Chaque ligne garde le nœud qui l'a
  écrite : une erreur de `slangc` revient à son nœud (le diagnostic porte son numéro), qui
  s'encadre en rouge dans le graphe, et l'inspecteur du shader le nomme. Le graphe trouve
  lui-même une partie des erreurs, sans compiler : paramètre au nom invalide ou en double,
  *Texture* sans texture, *Expression* sans sortie. *Code* ouvre le code produit dans l'éditeur
  de texte, en lecture seule.
- **Panneau Shader Graph**, dans le dock du bas comme l'Animator :
  - les onglets des fonctions, annuler et refaire (aussi Ctrl+Z, Ctrl+Y), cadrer le graphe, et
    *Code* ;
  - un clic droit ajoute un nœud au point cliqué, par catégorie ; le menu ne propose que les nœuds
    que la fonction ouverte accepte ;
  - glisser d'un port à un autre crée un lien, et glisser depuis une entrée liée détache son lien ;
  - les nœuds se déplacent à la souris ; la vue glisse au bouton du milieu ou au bouton droit et
    zoome à la molette ;
  - Ctrl+D duplique le nœud choisi, Suppr l'efface ;
  - une infobulle donne le nom et le type de chaque port.

  Chaque geste terminé écrit le fichier et le réimporte, et la scène suit. Un double-clic sur un
  graphe dans FileSystem ouvre le panneau.
- **Inspecteur** : le nœud choisi y montre ses réglages et les valeurs de ses entrées sans lien,
  jusqu'au choix d'une autre entité ou d'un autre asset. L'inspecteur du graphe a *Open Graph*,
  *Code*, *New Material*, et ses modes de rendu en cases à cocher.
- *Create New* propose **Shader Graph**, avec son type, et ouvre le panneau sur le nouveau
  graphe ; un nouveau `.dvxshader` s'ouvre de même dans l'éditeur de texte.
- **Bac à sable** : un champ de force s'ajoute à `shaders.dvxscene`, en 15 nœuds. C'est un fresnel
  bleu traversé de bandes de bruit qui montent avec le temps, additif et vu des deux côtés.

### Shaders pilotés par le code

Jalon 68, comme Godot, en deux portées :

- **Le matériau, partagé** : `setShaderParameter` change un uniform du matériau, donc tous les
  objets qu'il dessine, comme le `set_shader_parameter` d'un `ShaderMaterial` (le vent sur toute
  l'herbe). En C++, `AssetManager::setShaderParameter`, `setShaderTexture` et `shaderParameter` ; en
  C#, `Materials.SetShaderParameter` (nombre, vecteur, entier, booléen ou texture) et
  `GetShaderParameter`. Le fichier `.dvxmat` garde sa valeur : quand l'éditeur arrête le jeu, les
  matériaux changés reprennent celle de leur fichier. Changer un uniform inconnu, un uniform par
  instance ou une texture avec un nombre est une erreur, une exception en C#.
- **L'objet, avec `instance uniform`** : un shader `spatial` ou `canvas_item` déclare
  `instance uniform float flash : hint_range(0.0, 1.0) = 0.0;`. Chaque objet dessiné avec le
  matériau peut lui donner sa propre valeur (le flash d'un seul ennemi touché), et les autres
  gardent la valeur par défaut du shader ; le matériau ne la règle jamais.
  - Les valeurs vivent dans le renderer : `MeshRenderer`, `SkinnedMeshRenderer`, `SpriteRenderer`
    et `Tilemap` gardent les noms et les valeurs dans deux listes cachées, enregistrées avec la
    scène, copiées et annulées comme le reste du composant.
  - En C++, `setInstanceShaderParameter`, `instanceShaderParameter` et
    `resetInstanceShaderParameter` (`devex/scene/InstanceShaderParameters.hpp`) ; en C#, les mêmes
    sur `Entity` (`entity.SetInstanceShaderParameter("flash", 1.0f)`).
  - Les tweens les atteignent par `"SpriteRenderer.instance_shader_parameters/flash"`, le chemin de
    Godot, depuis le code comme depuis un `Tweener`. Une valeur que l'objet ne donne pas encore part
    du défaut du shader.
  - Comme Godot, pas de texture par instance ; les shaders `particles` et `sky` n'en ont pas non
    plus, leurs objets se dessinent tous pareil.
  - Dans les graphes, un nœud *Parameter* a une case *Per Instance*, et son titre devient
    *Instance Parameter*.
- **Rendu** : chaque image, l'extraction écrit les valeurs de chaque objet, dans l'ordre des
  `instance uniform` du shader, dans un tampon de la frame ; le dessin d'un maillage (constantes
  poussées) et chaque sprite ou tuile portent l'endroit où elles commencent. Un objet qui ne donne
  aucune valeur ne coûte rien : le shader lit alors le défaut dans le tampon du matériau.
- **Éditeur** :
  - les renderers ont une section *Instance Shader Parameters* dans l'inspecteur, avec un réglage
    par `instance uniform` du shader de leur matériau, selon ses indications (curseur, couleur,
    case), une marque sur les valeurs données et un bouton qui reprend le défaut ;
  - l'inspecteur d'un matériau ne montre pas les `instance uniform`, il les nomme ;
  - l'éditeur de texte colore `instance`.
- **Fichiers des scènes** : une liste cachée vide n'est plus écrite, pour que les renderers sans
  valeur gardent leurs fichiers d'avant ; elle se relit vide. Les surcharges des préfabs comparent
  toujours les listes complètes.
- **Bac à sable** : trois cristaux de `shaders.dvxscene` partagent un matériau et brillent chacun
  de sa couleur, l'un pulsant par un `Tweener` ; dans le jeu de plateformes, le chevalier
  clignote en blanc quand l'eau le renvoie au départ et quand il prend une pièce (un tween de son
  `flash` depuis `code/Platformer.cs`), et le vent souffle par rafales sur toute l'herbe
  (`Wind2D`, qui change le matériau).

### Une seule interface, deux usages

- **La question** : l'éditeur est en Dear ImGui, les jeux ont `Devex::Ui`. Écrire deux systèmes
  d'interface serait le double du travail et de la maintenance ; c'est ce qu'Unity a longtemps fait
  avant de converger. Godot, lui, dessine son éditeur avec les mêmes nœuds que les jeux, et s'en
  porte bien. **La cible est donc une seule interface, celle des jeux, qui grandira jusqu'à porter
  l'éditeur.**
- **Pourquoi pas d'un coup** : l'éditeur demande des champs de saisie complets, des arbres de
  milliers de lignes, des tableaux, des séparateurs déplaçables, du docking, du glisser-déposer,
  des menus contextuels, des modales et des sélecteurs de couleur. Tout porter d'un coup rendrait
  l'éditeur moins bon pendant des mois ; `Devex::Ui` grandit donc d'abord, puis prend les panneaux
  un à un.
- **Le mythe du mode immédiat** : ImGui reconstruit son interface à chaque frame, mais le coût suit
  ce qui est visible, et l'éditeur tourne à plusieurs centaines d'images par seconde. `Devex::Ui`
  reconstruit d'ailleurs sa liste de dessin à chaque frame elle aussi ; la différence est que son
  **état** vit dans des entités plutôt que dans le code qui dessine. Ce qui manque vraiment à ImGui
  est ailleurs : l'apparence est contrainte, il n'y a pas d'animation, et la mise en page ne suit
  pas la fenêtre.
- **Le chemin** : faire grandir `Devex::Ui` avec ce dont les jeux ont besoin de toute façon, et qui
  se trouve être ce qui manque à l'éditeur — saisie de texte, défilement et découpe, thèmes
  réutilisables, liaison de données, puis listes virtualisées et tableaux. Ensuite seulement,
  porter l'éditeur panneau par panneau : les deux peuvent cohabiter dans la même frame, puisque
  l'un est dessiné par le renderer et l'autre par ImGui.
- **Le début** (jalon 40) : un panneau de l'éditeur est **fait d'entités**, comme Godot fait son
  éditeur de nœuds : une scène à lui, un canevas en `constant_pixels`, un `UiWorld` qui le place et
  lui répond, et le code du panneau qui crée ses entités une fois puis lit ses actions
  (`wasClicked`, `wasChanged`, `contextTarget`...) comme un script de jeu. `tools::detail::UiPanel`
  le loge dans une fenêtre ImGui : il prend la place qui reste, lui donne la souris et les touches
  que la fenêtre reçoit (avec la saisie de texte et la position de la méthode de saisie par
  `ImGuiPlatformImeData`), et montre son image (`ImGui::Image` d'une surface d'interface) ; le
  dock reste celui d'ImGui en attendant. Ses unités sont des points de texte, à l'échelle où ImGui
  dessine les siens (ImGui mesure une police à sa ligne entière, Devex UI à son em : sans cette
  correction, les lettres étaient 36 % plus grandes que leurs voisines), si bien qu'il suit
  l'échelle de l'interface. `EditorUiKit` partage entre les panneaux les polices de
  l'éditeur (Inter normale et grasse, cuites en atlas de distances à 40 pixels), ses icônes
  (les SVG dessinés en textures blanches que les images teintent) et son **thème**, une liste de
  styles nommés (`panel`, `button`, `primary`, `row_selected`, `field`, `dropdown`...) refaits
  depuis les couleurs de l'éditeur quand elles changent. Les polices, le thème et les icônes ont
  des identifiants d'asset réservés que seul le kit résout. Premier panneau porté : le
  gestionnaire de projets.
- **La suite** (jalon 41) : *FileSystem* et *Output*. Les briques des panneaux (boutons, champs de
  recherche, menus qui prennent la hauteur de leurs entrées visibles, dialogues, infobulles aux
  couleurs de l'éditeur) sont partagées par `PanelBuilder`, et la police à chasse fixe
  (JetBrains Mono) rejoint le kit. Les deux listes sont **virtuelles** : seules les lignes à l'écran
  ont des entités, remplies d'après le défilement avant la mise en page ; l'arbre de FileSystem est
  aplati en lignes à chaque image selon les dossiers ouverts, et les dossiers du code sont relus
  une fois par seconde. Un panneau qui répond lui-même aux touches (l'arbre) coupe la navigation
  au clavier de Devex UI (`setKeyboardNavigation`). Le **glisser-déposer traverse la frontière**
  avec ImGui : ce que porte un panneau devient aussi un glisser ImGui
  (`ImGuiDragDropFlags_SourceExtern`, sans aperçu, l'infobulle d'ImGui prenant le relais hors du
  panneau), que la vue et l'inspecteur prennent comme les leurs ; un glisser ImGui qui passe sur
  le panneau y est annoncé (`carryFromOutside`), et ses cibles le prennent. Limite : les menus et
  les infobulles d'un panneau sont dessinés dans son image, ils ne peuvent pas en sortir (Godot en
  fait des fenêtres) ; les infobulles passent à la ligne pour y tenir.
- **Puis l'arbre de scène** (jalon 42), dans le même esprit que la fenêtre de création : lignes
  arrondies, icône teintée, guides fins, noms des entités de préfabs dans leur couleur, boutons de
  fin de ligne de la couleur de leur ligne (le pointeur les montre). Un panneau prend les glissers
  de tous les autres, portés par ImGui, sauf le sien : un fichier de FileSystem se lâche dans
  l'arbre. Tant qu'un champ de `Devex::Ui` a le clavier, ImGui le sait comme pour un de ses
  champs (`WantTextInputNextFrame`) : les raccourcis de l'éditeur laissent les lettres au champ.
  Les entrées de menu montrent leur raccourci contre leur bord droit.
- **Puis l'inspecteur** (jalon 43), celui des entités ; les inspecteurs des assets, des fichiers
  de code et des éléments du panneau Animator restent en ImGui dans la même fenêtre (dans un
  enfant qui défile, la fenêtre ne défilant plus elle-même), et le peintre de tuiles aussi, sous
  l'entité, comme Godot peint dans un panneau à part. **Comme Godot, en plus soigné** : une carte
  arrondie par composant, repliée depuis son en-tête (icône teintée, nom en gras, menu ⋮ et clic
  droit : *Remove Component*), des groupes repliables, une ligne par champ dont le contrôle suit
  la valeur. Les nombres se **glissent de côté** (Maj pour dix fois plus fin, le curseur devient
  une double flèche) et se **tapent** après un clic, sommes comprises ; les vecteurs sont des
  cases x, y, z, w aux lettres colorées ; les rotations s'éditent en angles d'Euler gardés tels
  quels pendant l'édition, pour qu'ils ne sautent pas ; les couleurs ouvrent un **sélecteur
  maison** (carré saturation-luminosité, barre des teintes, barre d'opacité sur damier,
  hexadécimal, et les nombres de la valeur, qui peuvent dépasser 1 pour une lumière) ; les
  énumérations, couches, groupes de sons, couches de tri, assets et entités sont des listes
  déroulantes ; les champs d'assets et d'entités prennent ce que FileSystem et l'arbre y lâchent,
  et ne s'éclairent que pour ce qu'ils acceptent (un glisser d'asset entre dans le panneau
  typé `asset:texture`, `asset:mesh`...). Un champ qu'un style écrit est grisé et dit pourquoi ;
  une valeur qui diffère du préfab est marquée d'un trait et d'un libellé en gras, et son menu
  (clic droit) la ramène. Le statut du style d'un élément, les commandes d'un émetteur et la
  cuisson du maillage de navigation ont suivi.
- **Comment le panneau suit la scène** : les entités du panneau sont refaites quand la
  **signature** de ce qu'il montre change (scène, entités choisies, composants qu'elles
  partagent, taille des listes, préfab, génération du registre des composants, taille du texte),
  et seulement alors ; à chaque image, les contrôles reprennent les valeurs de la scène (sauf ceux
  en cours d'édition), puis, après la mise à jour de l'interface, les changements vont à la scène
  en direct. **Une édition est un pas d'annulation** : il commence au premier changement (les
  valeurs de toutes les entités sont gardées) et se clôt quand plus rien ne tient le contrôle
  (`UiWorld::held()`, `editedField()`), si bien qu'un glisser, une frappe ou un réglage du
  sélecteur font chacun un pas ; un clic (case, liste, dépôt) en fait un tout de suite. Plusieurs
  entités montrent ce qu'elles partagent, un tiret où elles diffèrent (le format d'un nombre sans
  `{}`, le texte indicatif d'un champ, celui d'une liste sans choix) ; un nombre d'un vecteur ne
  change que cet axe chez chacune. Les longues listes (assets, entités de la scène) ne sont faites
  qu'au moment où elles peuvent s'ouvrir : sous le pointeur, avec le focus ou déjà ouvertes
  (`UiWorld::listedDropdown()`). Limites : pas de recherche dans ces listes (dix lignes et la
  molette), des libellés coupés plutôt qu'abrégés (l'infobulle donne `Composant.champ`), et le
  sélecteur de couleur reste dans l'image du panneau.
- **Puis le reste de la fenêtre** (jalon 44) : les assets, les fichiers de code et les éléments du
  panneau Animator ont chacun leur **page**, faite des mêmes pièces que les entités (en-tête avec
  l'icône et le fichier, cartes repliables, lignes d'un libellé et de ses contrôles, notes, rangées
  de boutons, grilles de sprites qui passent à la ligne avec la largeur du panneau). Une page
  (`InspectorPage`) dit sa signature, se construit, reprend ses valeurs avant la mise à jour de
  l'interface et lit ensuite ce qui a été cliqué, tapé, glissé et lâché ; elle vit dans le fichier
  de son domaine (`TextureInspector.cpp`, `CurveInspector.cpp`, `AnimatorPanel.cpp`...). Il n'y a
  plus d'ImGui dans l'Inspecteur : texture (aperçu sur damier avec la grille de découpe et les
  pivots), modèle, son (forme d'onde et tête de lecture), courbe (graphe dont on glisse les clés
  et les pentes, double clic pour ajouter, clic droit pour lisser, aplatir, redresser ou
  supprimer, préréglages), sprite frames (animations, aperçu qui joue, images réordonnées, doublées
  et supprimées depuis leur menu, sprites lâchés après une image ou au bout), tileset (palette
  animée, sprite, collision, données, images d'une tuile), animator (résumé), états et transitions
  de l'Animator (clips, paramètres, conditions, ordre), fichier de code, tout autre asset (son nom,
  son fichier, *Reimport*), et le peintre de tuiles sous le Tilemap d'une entité.
- **Les réglages d'import attendent** *Reimport*, comme dans le dock Import de Godot : une option
  changée est marquée et gardée de côté, *Revert* l'oublie, *Reimport* les écrit toutes dans le
  `.dvxmeta` et importe le fichier une seule fois (`AssetDatabase::setImportOptions`). Une texture
  n'est plus recompressée à chaque clic.
- **Puis les réglages et les dialogues** (jalon 45). Les pièces des pages quittent l'inspecteur
  pour une base commune, `FormUi` (cartes, lignes, bascules, listes, nombres, champs, pastilles de
  couleur et leur sélecteur, notes, rangées de boutons, grilles de sprites), dont héritent
  l'inspecteur et toutes les fenêtres ; les cartes des pages d'assets se replient désormais,
  comme celles des composants. **Editor Settings et Project Settings comme dans Godot** : les
  sections à gauche, un **filtre** au-dessus qui trouve un réglage par son nom dans toutes les
  sections (une carte dont le nom, ou celui de sa section, contient le filtre se montre entière ;
  les autres ne gardent que leurs lignes qui le contiennent, et les sections sans rien pâlissent),
  les cartes de la section choisie à droite. Project Settings a sept sections : *Application*
  (nom, scène de démarrage choisie dans la liste des scènes, icône lâchée depuis FileSystem),
  *Window*, *Physics*, *Collision Layers* (les noms, puis la **matrice en triangle aux noms
  penchés** par `UiRect.rotation` ; le texte ignorait jusqu'ici la rotation et l'échelle de son
  élément, il les suit désormais comme les images, dans les jeux aussi), *Sorting Layers* (montées, descendues,
  retirées), *Audio* et *Input Map*. Chaque action d'entrée a sa carte ; une liaison se choisit
  dans la **fenêtre d'événement**, comme celle de Godot : elle écoute la prochaine touche ou le
  prochain bouton de manette pressé, et liste toutes les touches, boutons, axes et sticks par
  appareil, avec un filtre (taper dans le filtre n'est pas une liaison ; Échap renonce).
  - **Où les modifications vont** : le thème s'applique pendant qu'on le change (la fenêtre
    garde la taille de son texte tant qu'un de ses contrôles est tenu, puis se refait), et
    s'enregistre dans les réglages de l'utilisateur une fois l'édition finie. Le projet est
    édité sur une copie, écrite dans le `.dvxproj` quand plus rien n'est glissé ni tapé ; un
    champ texte ne compte qu'une fois quitté (Entrée ou clic ailleurs, Échap l'abandonne). Les
    noms qui n'ont pas de sens sont corrigés à l'écriture (nom du jeu vide, couches de tri
    en double).
  - **Des fenêtres flottantes**, pas des modales : Editor Settings, Project Settings, Export et
    C# Debugging restent des fenêtres qu'on déplace et redimensionne, pour voir le thème changer
    ou régler un volume pendant que le jeu tourne ; leur contenu est une image de `Devex::Ui`
    qui les remplit. **Les dialogues** (New Script, modifications non enregistrées, About) sont
    une carte au milieu de la fenêtre sur un voile, comme la fenêtre de création ; New Script
    vérifie le nom pendant qu'on le tape (identifiant, composant existant, fichier déjà dans
    `code/`) et montre le fichier qu'il écrira. *Save as Prefab* reste le dialogue de fichier du
    système.
  - Chaque fenêtre a son image (surfaces 7 à 11) ; le pool de descripteurs du backend Vulkan
    d'ImGui passe de 16 à 64 jeux, une image par fenêtre et par image en vol. Limites : pas de
    bouton de retour à la valeur par défaut par réglage (seulement *Reset to Defaults* pour le
    thème), et la fenêtre d'événement ne prend les boutons de la souris que dans la liste.
- **Puis les panneaux de mesure** (jalon 46). **Statistics devient des moniteurs, comme ceux de
  Godot** : l'appareil en haut (GPU, pilote, présentation, swapchain), puis une carte repliable par
  mesure avec sa courbe sur les 240 dernières images, sa valeur actuelle et son maximum — durée
  d'image (avec les repères 60 et 30 FPS), draw calls, instances écartées, mémoire GPU, envois,
  entités — et les ressources en dessous ; l'infobulle d'une courbe donne la valeur de l'image sous
  le pointeur. Les mesures sont relevées à chaque image, panneau montré ou non (`Monitors`).
  **Le Profiler** garde sa forme : une barre par image (le travail en couleur, l'attente pâle
  au-dessus, verte, jaune ou rouge selon la durée ; un clic regarde l'image et met en pause), la
  timeline des zones de l'image regardée (une ligne par thread, zones imbriquées, zoom à la
  molette autour du pointeur, glisser pour se déplacer, double clic pour tout revoir, infobulle de
  la zone sous le pointeur), et les onglets CPU (arbre repliable des temps, total, propre et
  appels), GPU (passes du graphe de rendu) et Memory (assets chargés). Côte à côte dans un panneau
  large, l'un au-dessus de l'autre dans un haut, avec une barre à glisser entre les deux.
  - **Des entités réutilisées pour la timeline** : chaque zone visible prend un rectangle dans une
    réserve et y est placée à chaque image ; seules les zones en vue en ont un. Les infobulles
    viennent de Devex UI ; le zoom et le glisser sont lus à la main dans l'entrée du panneau. Le
    temps d'attente de chaque image enregistrée est trouvé une fois, et seule la zone sous le
    pointeur écrit son infobulle : le panneau ne coûte presque rien en Release.
  - Le Profiler ouvert depuis le menu passe devant les autres onglets de son dock.
- **Puis le cadre de l'éditeur** (jalon 48) : la barre de menus, la barre d'état, les onglets des
  scènes et la barre d'outils de la vue. Ce sont des bandes fines, chacune un panneau Devex UI dans
  sa fenêtre ImGui (surfaces 14, 16 et 17) ; le dock entre elles reste celui d'ImGui.
  - **Une couche au-dessus de la fenêtre pour les menus et les infobulles.** Une bande de trente
    points n'a pas la place de dessiner un menu ni une infobulle dans sa propre image. Choix : une
    **couche** (surface 15) qui couvre toute la fenêtre, transparente, dessinée seulement tant
    qu'un menu est ouvert ou qu'une infobulle se montre ; elle ne prend la souris que pour un menu.
    Écarté : agrandir l'image de chaque bande (elle couvrirait les panneaux et leur prendrait la
    souris) et garder les menus d'ImGui (deux apparences pour les mêmes menus). Côté moteur,
    `UiWorld::setTooltipsDrawn(false)` et `UiWorld::shownTooltip` laissent un outil montrer
    l'infobulle ailleurs que dans l'image ; `UiPanel::setTooltipsOutside` s'en sert.
  - **Des menus décrits en données** (`MenuEntry` : icône, libellé, raccourci, coche, séparateur,
    action, entrées du sous-menu). Un seul `UiPopup` de type menu les montre, avec le sous-menu
    **dans le même popup**, à côté de l'entrée survolée : un appui dans le sous-menu n'est pas un
    appui hors du menu. Comme dans toute barre de menus, un titre ouvre son menu au clic, et le
    pointeur sur un autre titre y passe tant qu'un menu est ouvert ; une entrée qui n'ouvre qu'un
    sous-menu ne ferme rien ; Échap ou un appui ailleurs ferme. Les bandes et les menus ne font
    qu'**emprunter le clavier** : il revient à la fenêtre où l'on travaillait dès que le menu se
    ferme ou que le bouton est lâché, avant que l'entrée choisie n'agisse (elle peut ouvrir sa
    propre fenêtre).
  - **Les onglets des scènes, comme dans Godot** : glisser un onglet sur un autre prend sa place
    (`UiDragSource` et `UiDropTarget`, `SceneTabs::move`), la croix ou le bouton du milieu ferme, un
    point marque ce qui n'est pas enregistré, l'infobulle donne le chemin, **+** ajoute une scène
    et reste en vue au bout des onglets ; quand ils débordent, la molette les fait défiler et
    l'onglet qui vient à l'écran est ramené en vue. L'onglet affiché prend la couleur de la barre
    d'outils sous lui. Pendant le jeu : ni croix ni **+**, et un mot sur le jeu (*Playing*,
    *Paused*) à la place des outils.
  - **Des boutons clairs tant qu'on ne les survole pas** : les styles teintent la couleur d'un
    bouton, et un bouton transparent n'a rien à éclaircir. Les boutons des barres changent donc de
    style — `bar_button`, `bar_hover` sous le pointeur, `bar_selected` tant que ce qu'ils
    représentent est actif — ce qui marche aussi sur le thème noir, où multiplier ne donne rien.
  - **La barre des outils par-dessus un jeu (F1) est la même** (`MenuBarUi`), avec ses deux menus,
    *Edit* et *View*. `ToolsOverlay::openMenu` ouvre un menu comme un clic sur son titre, pour les
    tests.
  - Coût mesuré sur le banc caché, en Debug : 7,1 → 7,9 ms par image pour les trois bandes (0,2 ms
    les menus, 0,1 ms la barre d'état, 0,2 ms l'en-tête de la vue) ; la couche ne coûte rien tant
    qu'elle ne montre rien. Limites : un seul niveau de sous-menu, toujours ouvert à droite ; pas
    d'accès aux menus par Alt ; l'appui qui ferme un menu n'agit pas sur ce qui est dessous ; pas
    de menu contextuel sur les onglets (ajouté depuis, voir le jalon 51) ; les onglets des panneaux
    ancrés restent ceux d'ImGui.
- **Puis le retrait d'ImGui, seconde étape** (jalon 56) : ImGui n'est plus compilé. Les outils
  écrivent leurs points et leurs couleurs en `math::Vec2` et `math::Vec4`, comme le reste du moteur ;
  les déclarations sans valeur partent de zéro, comme `ImVec2` et `ImVec4`, puisque GLM ne
  l'assure pas. `imgui` (avec ses features docking, freetype et sdl3-binding) quitte `vcpkg.json`,
  FreeType avec lui ; la fenêtre *About* ne les cite plus.
- **Puis le retrait d'ImGui, première étape** (jalon 55) : ImGui ne tourne plus. Plus de
  contexte, plus de backends SDL3 et Vulkan, plus de style ni d'atlas de polices ; seuls ses types
  de vecteurs restent dans les sources des outils, et la dépendance, jusqu'à la seconde étape.
  - **Un compositeur à Devex UI** : la couche des outils est une interface de plus du
    `RenderWorld`, faite des mêmes sommets, indices et lots que celle des jeux, dessinée par le même
    pipeline. Un lot peut lire, au lieu d'une texture, l'image de la scène ou celle d'une surface
    (`UiSource`) ; le renderer les loge dans des emplacements réservés du tableau de textures, un
    bloc par frame en vol, si bien que le shader n'a pas changé. `EditorHosts::compose` y pose un
    quad par fond et par image, les couleurs qui se suivent dans un seul lot. Écartés : une passe
    à part qui ne saurait que copier des images (une seconde façon de dessiner), et un arbre unique
    de `Devex::Ui` pour tout l'éditeur (une refonte de chaque panneau pour le même résultat).
  - **Rien de plus par image** : l'éditeur posait déjà ses images ; elles ne passent plus par la
    liste de dessin d'ImGui, ni par ses jeux de descripteurs (un par image et par frame en vol), ni
    par sa passe. Une surface n'est plus dessinée quand les outils sont cachés (F1 fermé).
  - **Des mesures à la Godot** (`ThemeMetrics`, voir *Thème*) : barre de menus et barre d'état,
    onglets et espaces du dock, marge des panneaux et titre des modales suivent l'espacement de
    Godot plutôt que le style d'ImGui. La fenêtre et l'échelle des points viennent de la fenêtre
    elle-même (`setEditorScreen`).
  - **Le filtre des entrées** du jeu devient `Platform::setToolsInputCapture`. Le fichier
    `devex-editor.ini` (`devex-tools.ini` sur un jeu), qui ne tenait plus que la place des fenêtres
    d'ImGui, n'est plus écrit : `ToolsOverlay::create` ne le prend plus. Le backend Vulkan copié
    dans `third_party/imgui` part avec lui.
- **Puis l'entrée et l'aiguillage** (jalon 54). L'éditeur lit lui-même le clavier et la souris, et
  décide lui-même qui les reçoit ; les fenêtres d'ImGui disparaissent. ImGui ne fait plus qu'afficher
  les images où l'éditeur les pose, et donne encore quelques mesures de son thème (taille du texte,
  marges) : son retrait vient ensuite.
  - **L'entrée des outils** : la plateforme tient une seconde `Input`, qui voit tout ce que font les
    appareils, alors que celle du jeu perd ce que les outils gardent pendant Play. `EditorInput` la
    lit à chaque image : les touches, les lettres de la disposition du clavier pour les raccourcis
    (Ctrl+Z annule aussi en AZERTY), les boutons avec le double clic et le glisser mesurés, la
    molette, le texte tapé. La plateforme gagne aussi la forme du pointeur et l'endroit où s'ouvre la
    méthode de saisie du système, que les champs demandent.
  - **L'aiguillage** : `EditorHosts` remplace les fenêtres d'ImGui. Chaque partie de l'éditeur y
    déclare à chaque image où elle se tient, dans une couche (le dock, les panneaux, les bandes du
    cadre, les modales, les menus) ; le pointeur trouve l'hôte du dessus parmi ceux de l'image
    d'avant, comme ImGui trouvait ses fenêtres, et un clic donne le clavier à ce qu'il touche, sauf
    aux bandes et au dock, qui le laissent où il était. Un clic hors de tout hôte (le jeu sous les
    outils, F1) le rend au jeu. Un compositeur pose ensuite les fonds et les images, de la couche du
    bas à celle du haut. `UiPanel` prend sa place, sa souris et son clavier là, sans rien savoir des
    fenêtres.
  - **Pendant Play, comme avant** : le jeu reçoit le clavier tant que la vue l'a, et la souris
    au-dessus de la vue ; les raccourcis de l'éditeur (F5, F8…) marchent toujours, puisque les outils
    lisent leur propre entrée. Un raccourci sans Ctrl ni Alt laisse ses lettres au champ qu'on tape.
  - **Le glisser d'un panneau à l'autre** ne passe plus par ImGui : ce que porte un panneau est porté
    pour tout l'éditeur (`EditorDrag`) jusqu'à ce que le bouton lâche, les autres panneaux le
    prennent comme avant, et la vue prend les assets lâchés sur son image.
  - Plus de 400 appels à ImGui sont partis des outils ; il en reste une quarantaine, pour le contexte,
    l'image, et les mesures du thème. L'éditeur prend 0,49 ms de processeur par image en Release.
  - Vérifié ensuite à l'écran, par-dessus un jeu (F1 dans `devex-player`) : les panneaux n'y
    montraient plus que leur fond depuis qu'ils sont faits avec l'interface du moteur, parce que
    l'application ne leur demandait leurs images que dans l'éditeur. Elle les demande maintenant
    dès que les outils sont là.
- **Puis les modales** (jalon 53). Le voile et le cadre des fenêtres modales viennent de
  l'interface du moteur, plus d'ImGui.
  - **Les fenêtres de réglages deviennent des modales**, comme dans Godot : Editor Settings,
    Project Settings, Export et C# Debugging s'ouvrent au milieu, sur un voile, et tiennent
    l'éditeur jusqu'à ce qu'on les ferme. Un cadre porte leur titre et une croix ; Échap les ferme
    quand on n'est pas en train d'écrire dans un champ. Elles ne se déplacent plus et ne changent
    plus de taille. Écartées : des fenêtres déplaçables et redimensionnables en Devex UI, plus
    longues à faire, et que Godot ne propose pas pour ces réglages.
  - **Une couche modale** (surface 23) dessine le voile sur tout l'éditeur et, pour une fenêtre
    de réglages, le cadre avec son titre et sa croix. Le panneau du dialogue remplit la carte au
    milieu, comme avant. Les modales ouvertes forment une pile : la dernière ouverte se montre, les
    autres attendent dessous, et une modale que plus personne ne demande est oubliée à l'image
    suivante. Tant qu'une modale est ouverte, les raccourcis de l'éditeur ne répondent pas.
  - La fenêtre de création, les dialogues (nouveau script, changements non enregistrés, À propos)
    et les fenêtres de réglages passent tous par `beginModal` et `endModal`, à la place de
    `BeginPopupModal` et des fenêtres flottantes d'ImGui. Une fenêtre ImGui sans fond, sur tout
    l'écran, les tient encore, comme les fenêtres qui tiennent les panneaux, jusqu'au retrait
    d'ImGui.
- **Puis le dock** (jalon 52). ImGui ne place plus les panneaux. Il restait, pour quitter ImGui :
  le dock, les fenêtres modales, l'entrée (clavier, souris, raccourcis, presse-papiers), le glisser
  entre panneaux, et l'affichage des images. Le dock vient d'abord, le plus gros ; les modales,
  l'entrée puis le retrait d'ImGui suivront.
  - **Des emplacements comme ceux de Godot**, pas un arbre libre : deux à gauche, deux à droite, un
    sous les écrans, et au milieu les écrans 2D, 3D et Script (ou le jeu derrière les outils, F1).
    Chaque emplacement tient ses panneaux en onglets ; un emplacement sans panneau montré se ferme,
    un côté sans aucun aussi, et les écrans prennent la place. Écartés : l'arbre libre d'ImGui (plus
    souple, bien plus long, moins proche de Godot) et les fenêtres flottantes (*Make Floating* de
    Godot 4), qui demandent plusieurs fenêtres et plusieurs swapchains.
  - `DockLayout` dit où est chaque panneau, lequel est devant, et comment la place se partage, en
    parts de la place du dock ; `placeDock` en tire les rectangles de la frame, et les tests les
    vérifient sans GPU. Un panneau que la disposition ne connaît pas va où la disposition par
    défaut le met (Output devant ses voisins sous les écrans).
  - Le dock est un panneau Devex UI (surface 22), sur toute la place entre la barre de menus et
    la barre d'état, derrière les panneaux : le fond autour d'eux, les onglets, et les barres
    entre les emplacements, qui s'éclairent sous le pointeur et suivent un glisser. Un onglet
    cliqué passe devant et donne le clavier à son panneau ; Profiler, Animation et Animator ont
    une croix, comme avant. Un onglet se glisse sur un autre emplacement : pendant le glisser, le
    dock passe devant les panneaux, qui se voient au travers, et montre où s'ouvrirait un
    emplacement vide (le tiers de son côté, ou le bord des écrans quand le côté est fermé).
  - Les panneaux restent des fenêtres ImGui, sans titre ni bord, que `beginDockedPanel` pose sur
    leur emplacement ; un panneau derrière un onglet ne s'ouvre pas du tout, comme ImGui le
    faisait. `focusPanel` remplace les `SetWindowFocus` qui amenaient un panneau devant. Le docking
    d'ImGui est coupé.
  - La disposition se garde avec le projet, dans `.devex/editor.dvx`, comme Godot la garde dans
    celui du projet ; le menu *Reset Layout* la remet. Par-dessus un jeu (F1), la disposition par
    défaut, et le milieu laisse passer le pointeur vers le jeu.
  - Coût mesuré sur le banc caché : 0,17 ms par image en Debug, 0,017 ms en Release, pour le dock
    lui-même.
- **Puis le ménage avant le dock** (jalon 51). Ce qui reste d'ImGui dans l'éditeur, une fois tous
  les panneaux portés, est le dock lui-même et les fenêtres qui accueillent les images des
  panneaux. Avant de s'y attaquer :
  - **Les dessins par-dessus la vue passent en Devex UI.** La vue et le 2D posent des marques
    (`ViewportMarks` : le rectangle d'une sélection à la souris, le cadre du jeu, le contour, les
    poignées et les ancres de l'élément d'interface choisi, le mot sur ce que montre l'écran, le
    cadre du jeu qui tourne) ; un panneau transparent (surface 21), d'une unité par pixel de la vue,
    les dessine avec des `UiLine`, des images et un texte, une fois que tout ce qui répond à la
    souris sur la vue a répondu. Il ne prend rien : la vue sous lui garde le pointeur.
  - **Les widgets ImGui sans appelant disparaissent** : `Widgets.hpp/.cpp` (boutons d'outil,
    listes, champs de recherche, grilles de propriétés, vecteurs glissés), le sélecteur d'asset en
    ImGui et `uiColorU32`.
  - **Mesures** (bancs cachés de `devex_tools_tests`, cinq passages, la médiane) : la disposition
    par défaut prend 7,9 ms par image en Debug, comme au jalon 48 ; l'écran Script sur un fichier
    de cinq mille lignes 13,0 ms, dont 3,5 ms à placer les lettres des lignes en vue ; le panneau
    Animator 6,7 ms. En Release l'image attend la synchronisation de l'écran (4,2 ms à 240 Hz), et
    l'éditeur prend 0,43 ms de processeur par image, 0,58 ms avec l'écran Script et ses cinq mille
    lignes, 0,44 ms avec l'Animator : ce que coûte une zone de texte ne grandit pas avec son texte.
  - **Puis les lignes d'une zone de texte gardent leurs lettres** d'une image à l'autre, comme les
    textes du jalon 47 : `TextCache::areaLine` garde chaque ligne en vue et son numéro, placés
    depuis l'origine et déplacés au dessin, et ne les place à nouveau que si leur texte change ;
    une ligne qui sort de la vue est oubliée. L'écran Script sur cinq mille lignes passe de 13,0 à
    10,5 ms par image en Debug (le dessin des panneaux de 4,8 à 2,6 ms), et de 0,32 à 0,23 ms de
    dessin en Release.
  - **Puis l'écran Script garde les couleurs de ses lignes** : les mots de chaque ligne en vue sont
    trouvés une fois et gardés tant que la ligne, son langage et le commentaire ouvert avant elle ne
    changent pas ; les couleurs des sortes de mots sont calculées une fois par image. L'écran Script
    passe de 10,5 à 9,5 ms par image en Debug, et le panneau de texte de 0,17 à 0,11 ms en Release
    (l'éditeur de 0,60 à 0,52 ms).
  - **Puis ce qu'on glisse hors d'un panneau se dit en Devex UI** : son nom suit le pointeur dans la
    couche au-dessus de l'éditeur, qui remplace l'infobulle d'ImGui, et c'est le même nom que dans le
    panneau (`ball.dvxscene`, plus `ball (scene)` au dehors). La vue qui accepte un asset ne
    s'encadre plus du rectangle d'ImGui (`ImGuiDragDropFlags_AcceptNoDrawDefaultRect`) : comme dans
    Godot, elle reste nette, et un matériau montre toujours la surface qui le prendra.
    `dragAsset`, une source de glisser ImGui sans appelant, disparaît. Le glisser reste un glisser
    ImGui sous le capot, pour que la vue le prenne, jusqu'au dock.
  - **Puis le C# colore les zones de texte** comme l'écran Script : `Ui.SetTextColors` (les mots),
    `Ui.SetTextHighlights` (ce qu'une recherche trouve), `Ui.SetTextMarks` (une erreur) et
    `Ui.VisibleTextLines` (ce qui vaut d'être coloré). Les positions comptent les caractères de la
    string C#, comme `IndexOf` ; le moteur les traduit en octets UTF-8 d'un seul passage sur le
    texte de la zone (une lettre hors du premier plan fait deux caractères et quatre octets), et
    range les couleurs dans l'ordre du texte, que le dessin demande. `UiWorld::setTextSpans` et ses
    voisins prennent la scène, pour garder ce qu'on donne à une zone que le monde n'a pas encore
    vue : depuis le `Start` d'un script. Écartés : les octets en C# (faux dès le premier accent) et
    la sélection et l'annulation, qui peuvent attendre qu'un jeu en ait besoin. Le bootstrap passe
    à la version 20.
  - **Puis le menu des onglets de scène**, au clic droit, comme celui de Godot : *Close Tab*,
    *Close Other Tabs*, *Close Tabs to the Right*, *Close All Tabs* et *Show in FileSystem*. Il
    s'ouvre sous le pointeur dans la couche au-dessus de l'éditeur, et tient les onglets par leurs
    identifiants, qui ne changent pas quand on les range. `PendingAction` ferme désormais une liste
    d'onglets : ceux qui ont des changements non enregistrés sont demandés une seule fois, dans la
    fenêtre qui les liste comme en quittant, et une scène vide prend la place de la dernière.
    *Show in FileSystem* amène le panneau devant, ouvre les dossiers autour du fichier, le choisit
    sans toucher à l'inspecteur, le met au milieu de la liste et efface un filtre qui le cacherait
    (`revealInFileSystem`). Écartés pour l'instant : les entrées d'enregistrement, que le menu
    Scene offre déjà, *Undo Close Tab* et *Play This Scene*.
  - **Puis Ctrl+K commente les lignes**, comme dans Godot : Ctrl+/ ne répondait pas sur un clavier
    AZERTY, où / se tape avec Maj. Les lettres suivent la disposition du clavier, Ctrl+K marche donc
    partout ; Ctrl+/ reste pour les claviers où / est une touche, et le / du pavé numérique aussi.
    Le menu Edit et la barre d'état de l'écran Script annoncent Ctrl+K. Au passage, le curseur et
    la sélection restent sur leurs lettres quand une ligne gagne ou perd `// ` : ils gardaient leur
    place en octets, ce qui envoyait le curseur d'une fin de ligne sur la suivante.
- **Puis l'éditeur de texte** (jalon 50), le dernier panneau en ImGui, qui reposait sur le champ
  multi-ligne d'ImGui (curseur, sélection, annulation, défilement). Le champ de Devex UI, `UiInput`,
  replace tout son texte à chaque image : bien pour une ligne, pas pour un fichier de code.
  - **`UiTextArea`, un composant du moteur**, comme Godot sépare `LineEdit` et `TextEdit` : un texte
    de beaucoup de lignes (celui du `UiText` à côté, comme pour un champ), qui défile dans les deux
    sens au lieu de revenir à la ligne. **Seules les lignes en vue sont placées** : le monde garde
    où commence chaque ligne et la largeur de la plus longue, ce qui fait coûter à un fichier de
    milliers de lignes ce que son écran montre. Écartés : étendre `UiInput` (le champ d'un
    formulaire et l'éditeur de code n'ont pas les mêmes règles) et une zone écrite dans les outils
    seulement (rien pour les jeux, et la logique d'édition hors du moteur).
  - Ce qu'il fait : curseur et sélection à la souris (double clic pour le mot, triple pour la ligne,
    glisser, Maj+clic), flèches, Ctrl+flèches par mots, Origine sur la première lettre puis le
    début de la ligne, Ctrl+Origine/Fin, pages ; Entrée garde l'indentation (`auto_indent`) et
    l'augmente après les caractères de `indent_after` ; Tab écrit des espaces jusqu'au prochain
    arrêt, déplace les lignes sélectionnées, Maj+Tab les ramène, et Retour arrière dans
    l'indentation recule d'un arrêt ; une tabulation du texte est aussi large que `tab_size`
    espaces ; copier, couper, coller (sans les retours chariot d'un autre système) ; lecture seule
    (`read_only`) ; numéros de ligne ; ligne du curseur éclairée ; barres de défilement à glisser ;
    molette.
  - **L'annulation vit dans le monde**, par zone : les lettres tapées à la suite font un pas
    jusqu'à la fin d'un mot, et **ce qu'un outil ou un script écrit dans le texte devient un pas
    comme un autre** — le monde garde le texte tel qu'il l'a vu et en déduit ce qui a changé (du
    premier octet différent au dernier). Rechercher-remplacer, commenter, compléter s'annulent
    donc d'un coup, sans rien demander aux outils. `forgetTextHistory` repart de zéro quand le texte
    devient un autre (un fichier relu).
  - **Les couleurs viennent de l'outil**, pour les lignes en vue seulement : des morceaux
    (`TextSpan`) que le monde garde hors de la scène, des morceaux dessinés derrière les lettres
    (ce que la recherche a trouvé) et des lignes marquées (erreurs d'une compilation). Le monde dit
    quelles lignes sont en vue, où est le curseur (pour la liste des complétions et l'IME), quelle
    ligne est sous le pointeur, et sélectionne à la demande. `UiInput` reçoit en plus les pages,
    Tab, l'annulation et le modificateur des mots, depuis l'éditeur comme depuis un jeu.
  - **L'écran Script, comme celui de Godot** : plus d'onglets ; à gauche la liste des fichiers
    ouverts (point des modifications, croix et bouton du milieu pour fermer, filtre) et, dessous,
    ce que le fichier montré déclare ; au-dessus du texte, des menus **File** (nouveau script,
    ouvrir, enregistrer, tout enregistrer, relire, éditeur externe, fermer), **Edit** (annuler,
    refaire, commenter) et **Search** (chercher, remplacer, suivant, précédent, aller à la ligne),
    qui passent par la couche au-dessus de la fenêtre ; les barres de recherche, de remplacement et
    d'aller à la ligne s'ouvrent au-dessus du texte ; la ligne du curseur, le langage et
    l'encodage dessous. **Chaque fichier ouvert a sa zone**, qui garde son curseur, son défilement
    et son annulation tant qu'il reste ouvert (avant, changer d'onglet remettait tout à zéro). La
    liste des complétions prend les flèches, Entrée et Tab au texte tant qu'elle est ouverte
    (`UiPanel::setInputFilter`), et reste fermée après un choix ou Échap jusqu'à ce qu'on tape
    autre chose.
  - Limites : pas de retour à la ligne automatique dans une zone ; pas de sélection en colonnes ni
    de curseurs multiples ; les couleurs par morceau ne sont pas encore offertes au C# (le
    composant, lui, l'est ; elles le sont depuis, voir le jalon 51) ; Ctrl+/ ne répond pas sur un
    clavier AZERTY (le menu Edit le fait ; Ctrl+K depuis, voir le jalon 51) ;
    la liste de tous les scripts du projet a disparu de l'écran : ils s'ouvrent depuis FileSystem.
- **Puis Animation et Animator** (jalon 49), les deux derniers panneaux ancrés encore en ImGui
  (surfaces 18 et 19). Ils demandaient au moteur deux choses qu'il n'avait pas, et que les jeux
  gagnent aussi : des traits et des marques.
  - **`UiLine`, un composant du moteur pour les flèches du graphe.** Une ligne brisée entre des
    points, donnés en unités depuis le coin haut gauche de son élément, avec son épaisseur, sa
    couleur, une pointe de flèche au bout ou au milieu (`arrow`, `arrow_size`) et la fermeture sur
    le premier point (`closed`) ; un quad par segment, et le coin que deux segments laissent ouvert
    à l'extérieur du virage est comblé. Écarté : des rectangles tournés pris dans une réserve, qui
    ne donnaient rien aux jeux et raccordaient mal. Les jeux s'en servent pour un arbre de
    compétences, des liens entre des éléments, un tracé sur une carte ; en C# comme tout composant.
  - **`UiPlot` avec des marques pour les clés.** Un clip a des milliers de clés : une entité par
    losange était trop. `UiPlotKind::Marks` dessine un losange par valeur, qui est alors une
    **place le long du tracé** entre `min_value` (bord gauche) et `max_value` (bord droit) ; ce qui
    est au-delà n'est pas dessiné, `line_width` est la demi-taille d'une marque, `highlighted` en
    dessine une dans la couleur d'éclairage, et `plotValueAt` rend la marque la plus proche sous
    le pointeur. Une piste de la timeline est donc une seule entité, quel que soit son nombre de
    clés, et zoomer ne fait que changer ses deux bornes.
  - **La timeline d'Animation, comme celle de Godot** : la règle reste en haut, les noms des os à
    gauche, les pistes défilent à la molette (avant, celles qui dépassaient étaient coupées) ;
    Ctrl+molette zoome autour du pointeur, Maj+molette ou le bouton du milieu glisse le long du
    clip, un double clic revoit tout le clip ; appuyer puis glisser sur la règle ou les pistes
    déplace la tête de lecture. Le clip se choisit dans une liste, qui ne lit tous les clips du
    projet que lorsqu'elle peut s'ouvrir.
  - **Le graphe de l'Animator garde ses gestes**, lus à la main dans l'entrée du panneau comme
    avant dans celle d'ImGui : clic pour choisir, glisser un état, bouton droit ou du milieu pour
    déplacer la vue, molette pour zoomer autour du pointeur, clic droit pour le menu de ce qui est
    dessous, *Make Transition* puis clic sur l'état d'arrivée, clips lâchés depuis FileSystem.
    Les nœuds sont des entités prises dans une réserve et placées à chaque image (un cadre de la
    couleur de la bordure, l'intérieur, deux textes, la progression de l'état en jeu) ; les liens
    sont des `UiLine`, et l'infobulle d'un lien passe par la couche au-dessus de la fenêtre. Les
    paramètres sont à gauche d'une barre qui se glisse (`UiSplitter`) : le nom se tape, la valeur
    se glisse ou se tape, et pendant le jeu ce sont les valeurs du jeu que l'on voit et que l'on
    change. Un changement est enregistré une fois lâché, en un pas de l'historique du panneau.
  - Les panneaux ouverts depuis le menu passent devant les autres onglets de leur dock. Limites :
    pas de barre de défilement horizontale sur la timeline zoomée ; les clés se lisent mais ne
    s'éditent pas (les clips viennent des modèles importés) ; les liens sont droits ; les traits
    ne sont pas lissés au-delà de ce que fait le rendu de l'interface.

### Interfaces

- **Modèle** : une interface est faite d'**entités et de composants**, comme le reste d'une scène,
  plutôt que d'un arbre séparé : la hiérarchie, les préfabs, l'inspecteur, l'annulation et le C#
  s'y appliquent sans rien de particulier. `Canvas` marque la racine d'une interface ; `UiRect`
  donne à chaque élément sa place ; `UiImage`, `UiText` et `UiButton` disent ce qu'il montre et ce
  qu'il répond ; `UiLayout` place les enfants à la place de leurs ancrages.
- **Canevas** : plein écran seulement, dessiné par-dessus le jeu dans l'ordre de son `sortOrder`.
  En `scale_with_screen`, l'interface est posée à sa résolution de référence puis mise à l'échelle
  pour la fenêtre, en mélangeant les rapports de largeur et de hauteur en logarithmes selon
  `match_width_or_height` ; en `constant_pixels`, une unité vaut un pixel. Un canevas non
  interactif laisse passer la souris.
- **Ancrages et marges** : `anchor_min` et `anchor_max` sont les fractions du parent dont
  dépendent les coins, `offset_min` et `offset_max` les écartent en unités. Des ancrages égaux sur
  un axe donnent une taille fixe, des ancrages séparés étirent l'élément avec son parent. Le pivot
  sert à la rotation et à l'échelle ; X va à droite et Y vers le bas, comme l'écran.
- **Conteneurs** : `UiLayout` range les enfants en ligne, en colonne ou en grille, avec un
  espacement, un remplissage et un alignement. Sur l'axe du conteneur, un enfant garde la taille de
  ses marges s'il ne s'étire pas, sinon il partage ce qui reste ; en travers il suit ses propres
  ancrages. Les enfants cachés ne prennent pas de place, ce qui referme le trou d'une entrée
  masquée. La grille donne à chaque case la même taille.
- **Polices** : un `.ttf` ou `.otf` est importé en **atlas de distances signées** (stb_truetype,
  `size` et `spread` en options d'import), ce qui garde les lettres nettes à toute taille sans
  cuire une police par taille. L'atlas est une texture à un canal (`R8Unorm`) ; le shader compare
  la distance lue au demi-seuil et adoucit le bord de la moitié d'un pixel, calculée à partir de
  l'étalement et de la taille dessinée. Sont cuits : le latin de base et Latin-1, le latin étendu A
  (le `œ` du français et les lettres d'Europe centrale), la ponctuation courante (tirets,
  guillemets courbes, points de suspension, la puce `•` d'un mot de passe) et `€`. Les autres
  écritures demanderont une police cuite pour elles. Les **paires de crénage** de la police (table
  `kern` lue par stb_truetype) sont cuites avec l'atlas, seulement celles qui bougent, triées pour
  être trouvées par dichotomie.
- **Lettres à leur taille** (jalon 77) : aux petites tailles des outils, les distances bavent
  (barres horizontales grises, fûts entre deux pixels). Comme Godot et Dear ImGui, les lettres sont
  donc dessinées par **FreeType** à la taille exacte où elles s'affichent : la police garde son
  fichier (`FontData::source`, artifact de police en version 3) et un `ui::GlyphAtlas` remplit au
  fil de l'eau des pages R8 de 1024² (rangées en étagères, une marge d'un pixel), dont il envoie
  à chaque frame les seules lignes changées par `Renderer::updateTexture`. Hinting **léger**
  (`FT_LOAD_TARGET_LIGHT`, comme FreeType le conseille pour l'écran) : les lettres se calent
  verticalement sans que les avances changent, si bien que la mise en page, le curseur et le clic
  entre deux lettres restent ceux des distances. Le stylo se pose au **quart de pixel** (le contour
  décalé avant d'être rempli) et la ligne de base sur un pixel entier ; les pages se lisent au
  pixel le plus proche, en lots `UiDrawKind::Glyph`. Au-delà de huit pages, l'atlas repart de zéro
  après la frame qui l'a rempli. Les distances restent pour le texte contourné, celui d'un élément
  tourné ou mis à l'échelle, l'aperçu agrandi des interfaces dans l'écran 2D et les lettres de plus
  de 256 pixels. Le gras simulé repasse la lettre décalée d'un pixel ou de 4 % de sa taille.
- **Texte** : `UiText` porte son texte, sa police, sa taille en unités, son alignement, le retour à
  la ligne (coupé aux espaces, sinon au caractère), l'interligne et un contour dessiné en
  repassant les lettres autour d'elles. La mise en page est pure (`ui::layoutText`) : elle rend des
  quadrilatères, les images en ligne et les **arrêts du curseur** (un avant chaque caractère et un
  en fin de ligne), et se teste sans GPU. Les champs, la sélection et le clic entre deux lettres
  s'appuient tous sur ces arrêts.
- **Texte riche** : avec `rich`, les marques `[b]`, `[i]`, `[color=#rrggbb]`, `[size=32]` et
  `[icon=0]` changent l'apparence d'un passage, et `[/b]`, `[/i]`, `[/color]`, `[/size]` la
  referment ; `[[` écrit un crochet, et une marque inconnue reste écrite telle quelle. Le gras est
  simulé en dessinant la lettre deux fois, l'italique en la penchant : une police ne cuit qu'une
  graisse. Les icônes sont les textures listées dans `icons`, à la taille du texte qui les entoure.
- **Découpe et défilement** : `UiRect::clip_children` découpe tout ce qui est dessous au rectangle
  de l'élément. Chaque lot de dessin porte son rectangle de découpe, appliqué en scissor : un
  changement de découpe coupe le lot. `UiScroll` déplace ses enfants de son `offset`, les découpe
  à lui-même, et la molette fait défiler la liste la plus profonde sous le pointeur, sans aller
  plus loin que ce que le contenu dépasse.
- **Neuf parts** : les bords d'une `UiImage` texturée sont des fractions **de la texture** : une
  bordure de 0,3 sur une image de 64 pixels dessine des coins de 19 unités quelle que soit la
  taille du rectangle, sans dépasser sa moitié. L'`AssetManager` retient la taille de chaque
  texture chargée pour cela.
- **Champs** : `UiInput`, posé à côté d'un `UiText` qui garde le texte tapé, rend un élément
  éditable. Un clic place le curseur entre deux lettres et commence une sélection que le glisser
  étend ; les flèches, Début et Fin déplacent le curseur (avec Maj, la sélection), Haut et Bas
  changent de ligne dans un champ multiligne ; Retour arrière et Suppr effacent un caractère
  entier, pas un octet. Ctrl+A, Ctrl+C, Ctrl+X et Ctrl+V passent par le presse-papiers de SDL ;
  un champ `password` montre un point par caractère et ne donne jamais son texte au
  presse-papiers. Entrée termine l'édition (`Ui.WasSubmitted("name")`) ou, en multiligne, va à
  la ligne ; Échap rend le clavier sans toucher au texte et sans fermer le menu autour.
  `max_length` limite en caractères, les caractères de contrôle n'entrent jamais, un texte de
  remplacement grisé s'affiche tant que le champ est vide, le curseur clignote, et `padding`
  écarte les lettres des bords. Le curseur est gardé en octets du texte réel ; pour un mot de
  passe, il passe au texte de points en comptant les caractères.
- **Saisie du système** : tant qu'un champ est édité, le runtime active la saisie de texte de SDL
  (`Platform::setTextInput`), ce qui fait composer les touches mortes et ouvre la méthode de
  saisie ; ce qui est tapé arrive dans `Input::typedText`, distinct des touches. Les touches
  tenues se répètent (`Input::wasKeyRepeated`) pour continuer d'effacer ou de déplacer. Les
  raccourcis de texte suivent la **lettre imprimée** sur la touche (`Input::wasLetterPressed`)
  plutôt que sa place : sur un clavier français, Ctrl+A est à la place du Q américain, et c'est
  bien lui qui sélectionne tout.
- **Curseurs et cases** : `UiSlider` fait glisser une valeur entre `min_value` et `max_value`,
  arrondie à `step` ; le rectangle est la piste, la partie remplie et la poignée sont dessinées
  par-dessus l'image. Les flèches le déplacent quand il a le focus, sans déplacer le focus.
  `UiToggle` s'inverse au clic ou au bouton de validation et dessine sa marque dans sa boîte.
  Tous deux prennent le focus comme un bouton et signalent leur changement par leur action
  (`Ui.WasChanged("volume")`) ; la valeur se lit dans le composant.
- **Liaison de données** : `UiBinding` lit un champ d'un composant — de son entité ou de celle
  qu'il nomme par `source` — par la réflexion, et écrit `format` dans le `UiText` voisin en
  remplaçant chaque `{}` par la valeur, une fois par frame avant la mise en page. Un nom comme
  `position.x` ou `color.a` choisit une composante ; `decimals` fixe les chiffres après la
  virgule. Un score, une barre de vie ou la valeur d'un curseur suivent ainsi le jeu sans script.
- **Thèmes** : un fichier `.dvxtheme` est un asset (`theme`) de **styles nommés** ; chaque section
  `[style name="panel" component="UiImage"]` donne des valeurs de champs d'un composant, et un
  style peut toucher plusieurs composants. Le canevas nomme son thème (`Canvas::theme`) et chaque
  élément le style qu'il suit (`UiRect::style`) ; `ui::ThemeApplier` écrit ces valeurs dans les
  composants de l'élément à chaque frame, avant la mise en page, par la réflexion, sans ajouter de
  composant qu'il n'a pas. Les valeurs qu'un style nomme appartiennent donc au thème : un script qui
  les change est repris à la frame suivante. Chaque texte de valeur n'est lu qu'une fois (le cache
  est indexé par le texte, qui reste juste quand un thème est relu), et un thème modifié s'applique
  à la frame qui suit sa réimportation.
- **Des styles compilés** : chaque style d'un thème est fait une fois en la liste des champs qu'il
  écrit (type de composant, champ, valeur lue, et pour les valeurs simples — nombres, vecteurs,
  booléens, énumérations — leurs octets, recopiés tels quels) ; le thème d'un canevas est demandé
  une fois par passe, et partagé par les éléments d'un même parent. Chercher chaque frame le style
  par son nom parmi une cinquantaine, puis le composant et le champ par leurs noms, coûtait à
  l'éditeur, fait de milliers d'éléments stylés, 14 ms par image en Debug : 1 ms désormais. Un
  thème qu'aucun élément ne suit est oublié, et tout est refait quand le code du jeu est rechargé.
- **Des lettres gardées** (jalon 47) : placer les lettres d'un texte (lire ses caractères, couper
  ses lignes, l'aligner) est la partie lente de son dessin, et la plupart des textes disent la même
  chose au même endroit pendant longtemps. `ui::TextCache` garde donc, **par élément**, les lettres
  telles qu'elles ont été placées, dans une boîte dont le coin est à l'origine : le dessin les
  déplace là où se tient l'élément, si bien qu'un texte qui défile ou qu'on déplace n'est pas
  replacé. Elles ne le sont que si le texte, son style, sa police ou la taille de sa boîte
  changent — une comparaison par image, sans hachage — et un texte qui n'est plus dessiné est
  oublié au balayage qui suit. Un champ garde à part ce qu'il contient et ce qu'il montre quand il
  est vide. `UiWorld` a son cache, que chaque dessin prend sauf si l'appelant donne le sien
  (`DrawContext::textCache`) ; les jeux en profitent sans rien faire. Les listes déroulantes
  ouvertes et les infobulles, passagères, sont placées à chaque image. Côté éditeur, les largeurs
  mesurées par les panneaux (`EditorUiKit::textWidth`) sont gardées par police et par taille.
  Mesuré sur Sandbox en Debug : la liste de dessin passe de 3,2 à 1,2 ms, et l'image de l'éditeur,
  à 26,5 ms avant les styles compilés, à 7,1 ms.
- **Profilage** : `UiWorld` mesure ses styles, sa mise en page et sa liste de dessin, et l'éditeur
  chacun de ses panneaux (arbre de scène, FileSystem, inspecteur, fenêtres...) : le panneau
  Profiler dit où va le temps. Un banc de mesure caché (`devex_tools_tests "Editor frame
  benchmark"`) ouvre une copie de Sandbox dans une fenêtre cachée et imprime ces zones.
- **Thèmes dans l'éditeur** : hors Play, l'éditeur applique lui aussi les thèmes à la scène éditée,
  pour que l'écran 2D et l'inspecteur montrent l'interface telle que le jeu la dessinera ; ces
  écritures ne passent pas par l'historique et ne marquent pas la scène comme modifiée. Dans
  l'inspecteur, les champs qu'un style écrit sont grisés et ne se modifient pas (une infobulle dit
  pourquoi), et une ligne sous le champ `style` dit combien de champs le style écrit, ou pourquoi
  il n'en écrit aucun (pas de thème sur le canevas, pas de style de ce nom), avec **Open** qui
  ouvre le thème dans l'écran Script. `ui::styleOf` trouve le style d'un élément : le thème du
  canevas le plus proche au-dessus de lui, puis le style de ce nom.
- **Dessin** : `ui::buildDrawList` transforme les éléments placés en sommets, indices et lots que
  le renderer dessine en une passe après le tonemapping, dans l'image du jeu (donc aussi dans le
  viewport de l'éditeur). Les lots se rejoignent tant que la texture et le genre ne changent pas ;
  les coins arrondis et les lettres ont leur propre shader. Les couleurs sont **linéaires**, comme
  partout dans le moteur, et l'écran 2D les convertit pour les montrer telles qu'elles seront.
- **Entrées** : `ui::UiWorld` place les canevas chaque frame, cherche l'élément sous le pointeur du
  plus haut canevas au plus bas et de l'élément dessiné en dernier au premier, et n'appelle un clic
  que si l'appui et le relâchement tombent sur le même bouton. Le clavier (flèches, Entrée, Échap)
  et la manette (croix, stick gauche, boutons sud et est) déplacent le focus vers le bouton le plus
  proche dans la direction demandée, en comptant double ce qui est de travers. Un bouton porte une
  **action** nommée que le jeu lit (`Ui.WasClicked("play")`), et teinte l'image de son entité selon
  qu'il est survolé, enfoncé ou inutilisable.
- **Manettes** : `Devex::Platform` ouvre les manettes SDL (quatre au plus), suit leurs boutons et
  leurs axes, applique une zone morte aux sticks et relâche ce qui restait pressé quand une manette
  est débranchée. `Input::isGamepadButtonDown`, `wasGamepadButtonPressed` et `gamepadAxis` les
  donnent au jeu.
- **Éditeur** : les interfaces s'éditent dans l'écran **2D**, qui montre les canevas visibles de la
  scène **rendus pour de vrai** (polices, images, coins arrondis, thèmes) par le renderer, dans le
  **cadre de ce que montre le jeu** : pour une scène 2D, la boîte de sa caméra principale quand
  elle est orthographique (le HUD apparaît au-dessus du niveau, là où le joueur le verra) ; pour
  une scène 3D, qui n'y montre que ses interfaces, le cadre d'une caméra 2D neuve à l'origine,
  entouré comme Godot entoure son viewport. L'écran **3D** d'une scène 3D les dessine par-dessus
  la vue, comme le jeu le fera, sans les modifier ; un bouton de sa barre les masque quand un menu
  plein écran cache la scène (la vue 3D de Godot ne les montre pas, ce que des propositions
  demandent). Les canevas sont placés comme le jeu les
  placerait sur l'image du viewport, puis réduits dans le cadre (`ui::placeDrawList` : échelle et
  décalage des sommets, des rectangles arrondis, des découpes et de la netteté des lettres) ;
  `ToolsOverlay::interfaceFrame` dit où, et le runtime les dessine hors du jeu. Un clic choisit
  d'abord l'élément dessiné (image ou texte) le plus haut, avant les entités du monde ; les
  conteneurs qui ne dessinent rien se choisissent dans l'arbre, pour qu'un panneau étiré sur tout
  l'écran laisse le monde en dessous à portée. Cliquer de nouveau descend à l'élément du dessous,
  le glisser le déplace, ses huit poignées le redimensionnent, ses ancrages sont marqués ; chaque
  geste devient une étape d'annulation sur `offset_min` et `offset_max`, et F cadre l'élément.
- **Popups et menus** : `UiPopup` marque un élément montré par-dessus le reste de son canevas
  tant qu'il est ouvert (son `UiRect` n'est visible que pendant ce temps). Un popup ouvert est
  placé après tout son canevas, donc dessiné au-dessus, servi le premier par le pointeur, et ni
  découpé ni défilé par ce qui l'entoure ; ouvert en un point (`openPopup(scene, popup, at)`), il y
  pose son coin haut gauche en restant dans le canevas, ou dans la zone des popups quand on en a
  donné une (`setPopupArea`, en pixels de l'image, qui peut déborder de l'image). La liste d'une
  liste déroulante passe au-dessus de son élément quand cette zone n'a plus de place dessous.
  `overBounds` donne ce que couvrent les menus ouverts et la liste, et `build(..., over)` les dessine
  dans une liste à part, pour qu'un outil les montre par-dessus ce qui entoure l'image (jalon 60).
  Un **menu** (`kind = menu`) se ferme quand
  un de ses boutons est choisi (avec les menus d'où il a été ouvert), quand le pointeur appuie
  ailleurs — cet appui ne fait rien d'autre — ou sur Échap. Une **modale** reste jusqu'à ce que le
  jeu la ferme et garde le reste de son canevas du pointeur et du clavier sous un voile
  (`veil_color`).
- **Menus contextuels** : `UiContextMenu` nomme un popup menu que le clic droit (`UiInput`
  `secondaryPressed`) ouvre sous le pointeur, sur l'élément ou sur un de ses descendants ;
  `contextTarget()` dit ensuite sur quoi le menu agit, comme la ligne d'une liste.
- **Infobulles** : `UiTooltip` montre une ligne d'aide près du pointeur quand il s'est posé
  `delay` secondes (0,5 par défaut) sur l'élément, même inutilisable ; un élément qui ne fait que
  dessiner, comme un texte posé sur une liste, laisse passer le pointeur vers ce qui est dessous.
  L'apparence (`TooltipStyle` : fond, texte, police, taille, marge, arrondi) est celle de
  l'`UiWorld`, dessinée en pixels par-dessus tous les canevas. Sans police à elle ni police par
  défaut (un jeu n'en a pas), une infobulle prend celle des textes de l'interface qu'elle aide :
  le texte de l'élément, sinon le plus proche autour de lui.
- **Listes déroulantes** : `UiDropdown` est un bouton dont le `UiText` montre l'option choisie
  (`selected`, écrit par l'interface), en retrait du bord gauche, avec une flèche à droite. Cliqué,
  il ouvre la liste de ses options sous lui (au-dessus s'il n'y a pas la place), aussi large que
  lui, dix options au plus que la molette fait défiler ; les flèches, Entrée et Échap y marchent
  aussi. Le choix est signalé par son action (`Ui.WasChanged("difficulty")`).
- **Découpe** : un élément qui découpe ses enfants et qui est sorti de la vue ne leur laisse rien,
  plutôt qu'une découpe vide, qui voudrait dire que rien ne les découpe : les lignes d'une liste
  défilée hors de sa vue n'y débordent plus.
- **Défilement, séparateurs, dépliants** : `UiScroll` dessine une **barre de défilement** tant que
  le contenu dépasse (`scrollbar`, `scrollbar_size`, `scrollbar_color`), dont le pouce se tire et
  dont la piste avance d'une page. `UiSplitter` partage son rectangle entre ses deux premiers
  enfants, côte à côte ou l'un sur l'autre, avec une barre que le pointeur tire (`position`,
  `min_size`). `UiFoldout` montre ou cache l'élément qu'il nomme (`content`), avec une flèche qui dit
  lequel : sections d'un inspecteur, ou branches d'un arbre quand les dépliants s'emboîtent. Ce
  qui est caché ne compte pas dans le contenu d'une zone qui défile, et une zone dont le contenu a
  rétréci revient d'elle-même à sa fin plutôt que de montrer du vide.
- **Barres et défilement doux** (jalon 78) : comme dans Godot 4 et les systèmes, le pouce d'une
  barre (d'un `UiScroll` comme d'une `UiTextArea`) est une **capsule** arrondie, fine au repos (40 %
  de `scrollbar_size`), à une unité du bord ; sous le pointeur, elle s'élargit à toute la barre,
  s'éclaircit et montre sa piste, plus encore tant qu'on la tient, en un dixième de seconde
  (`UiWorld` adoucit le survol de chaque barre, que `DrawContext::scrollbars` donne au dessin). La
  molette et la piste ne sautent plus : la liste **glisse** vers la cible en ralentissant (environ
  un dixième de seconde), les crans qui se suivent s'ajoutent à la cible, et ce qui change l'offset
  pendant le glissement (le pouce tiré, le curseur ramené à l'écran, le jeu) l'emporte.
- **Bordures, ombres, focus** (jalon 78) : une `UiImage` peut porter une bordure intérieure
  (`outline_color`, `outline_width`) et une **ombre douce** (`shadow_color`, `shadow_size`,
  `shadow_offset`), deux nouveaux lots du shader (`UiDrawKind::Outline` et `Shadow`, distance au
  rectangle arrondi). La liste ouverte d'un `UiDropdown` (`list_shadow_color`, `list_shadow_size`) et
  les infobulles (`TooltipStyle::shadowColor`) ont la leur. Un champ en cours d'édition s'entoure
  de `UiInput::focus_color` (`focus_width`). L'éditeur en habille ses menus, ses dialogues et ses
  infobulles (liseré et ombre) et ses champs (anneau de l'accent), comme Godot 4.
- **Cases à cocher** : comme celles de Godot 4, une `UiToggle` cochée remplit sa case de
  `check_color`, arrondie comme l'image dessous, et y trace une coche de `mark_color` sur
  `check_size` de la case : un lot `UiDrawKind::Check`, deux traits à bouts ronds que le shader
  lisse par leur distance, tracés jusqu'où `radius` le dit. Cliquée, la case se remplit en fondu
  pendant que la coche se dessine, en un sixième de seconde, et se défait de même (`UiWorld` suit les
  cases qui basculent, `DrawContext::toggles`). Décochée, l'éditeur la cerne d'un liseré.
- **Dialogues de l'éditeur** : leur hauteur était choisie à la main et le contenu la dépassait
  (*Create New Project* demandait 21 tailles de police pour 19,5) : les boutons touchaient le bord.
  Posés en dernier par `PanelBuilder::dialogButtons`, ils agrandissent maintenant le dialogue à ce
  qu'il contient, marges comprises, sans jamais le rétrécir.
- **Listes virtuelles et tableaux** : `UiVirtualList`, dans un `UiScroll`, prend la hauteur de
  `item_count` éléments de `item_size` unités mais n'a que les lignes visibles pour enfants :
  l'interface les place aux éléments qu'elles montrent et écrit dans `first` le premier, qu'un
  script lit pour les remplir. `UiTable` aligne en colonnes les cellules (enfants) de chaque
  `UiTableRow` en dessous de lui ; la ligne `header` redimensionne une colonne quand on tire le bord
  d'une cellule, et trie par une colonne quand on la clique (`sort_column`, `sort_ascending`, une
  flèche la marque) : le script trie ses lignes quand l'action du tableau change.
- **Glisser-déposer** : `UiDragSource` (un type, des données, une étiquette) laisse le pointeur
  emporter un élément, ou ce qui est dessous, une fois qu'il s'est éloigné de 6 pixels de
  l'appui : un clic qui tremble reste un clic, et un bouton emporté n'est pas cliqué. Pendant le
  glisser, l'étiquette (le premier texte de l'élément par défaut) suit le pointeur dans le style
  des infobulles, et la `UiDropTarget` sous lui qui accepte ce type s'éclaire
  (`highlight_color`) ; lâché dessus, `wasDropped(action)` et `dropped()` (source, cible, type,
  données, et l'endroit de la cible où il a été lâché, de (0, 0) en haut à gauche à (1, 1)) le
  disent au jeu, qui décide quoi en faire : ranger l'objet dans la case, l'échanger, le placer
  avant ou après une ligne.
  Échap repose ce qui est porté ; une cible ne prend jamais sa propre source. Un outil annonce un
  glisser venu d'ailleurs par `carryFromOutside`, chaque image où il dure. Comme chez Godot, rien
  ne bouge tout seul : Godot passe par `_get_drag_data`, `_can_drop_data` et `_drop_data` sur ses
  nœuds, Devex par des composants et des actions, comme le reste de son interface.
- **Champs numériques** : `UiNumberField` (valeur, bornes, pas, vitesse de glisser, décimales,
  format) donne à un `UiText` avec un `UiInput` le comportement du `EditorSpinSlider` de Godot, que
  les jeux ont aussi : appuyé puis déplacé de 3 pixels, il suit le pointeur de côté (Maj : dix fois
  plus fin), la valeur gardée à part pour que l'arrondi au pas ne la bloque pas ; cliqué sans
  bouger, il se tape, le nombre seul sélectionné, et se lit quand le champ est quitté (Entrée ou
  un clic ailleurs ; Échap le laisse). Ce qui est tapé peut être une somme (`2*3+1`, parenthèses,
  virgule ou point) et reprendre le texte du format (`90°`) ; un texte inchangé ne touche pas une
  valeur qui a plus de décimales qu'il n'en montre. Le texte suit la valeur par son format
  (`{} m`), sans les zéros de fin ; un format sans `{}` s'écrit tel quel. `formatNumber` et
  `evaluateNumber` sont publics.
- **Sélecteur de couleur** : `UiColorPicker` choisit une couleur linéaire, comme celles des images,
  dans un carré de saturation et de luminosité, une barre des teintes à droite et une barre
  d'opacité dessous, qu'on tire chacun jusqu'au relâchement. Le carré répartit la couleur telle
  que l'œil la voit (sRGB), dessiné en 8 × 8 cellules dont les coins sont justes, pour que le
  mélange linéaire du GPU entre eux reste proche ; un gris garde sa teinte, un noir sa saturation,
  et une couleur plus forte que le blanc son intensité. `devex/ui/Color.hpp` convertit entre
  linéaire et sRGB, TSV et hexadécimal.
- **Divers** : `UiWorld::held()` dit quel contrôle le pointeur tient (curseur, nombre, sélecteur) ;
  une `UiDropdown` sans option choisie montre son `placeholder`.
- **Sprites dans les images** : la texture d'une `UiImage` peut être un asset Sprite, comme
  l'`AtlasTexture` de Godot : l'image montre la partie de la texture que le sprite couvre, et ses
  bords en neuf parts sont des fractions du sprite. Le contexte de dessin résout les sprites avant
  les textures (`DrawContext::sprites`) ; le jeu ne lit comme sprite que ce que sa base d'assets dit
  en être un, pour ne jamais charger une texture comme le mauvais type. `preserve_aspect` garde la
  forme de l'image au milieu de son rectangle, pour les icônes et les aperçus.
- **Graphes** : `UiPlot` dessine une suite de valeurs entre deux bornes, en ligne (un quad fin par
  segment), en barres ou en barres en miroir (la forme d'onde d'un son), avec un repère vertical
  (la tête de lecture) ; les valeurs au-delà des bornes restent au bord. Les jeux s'en servent pour
  une jauge au fil du temps ; l'éditeur pour les sons, les courbes et les mesures. Chaque valeur
  peut avoir sa couleur (`colors`), une seconde série se dessine derrière la première dans la
  couleur de chaque valeur multipliée par `back_color` (l'attente derrière le travail), des lignes
  de repère traversent le graphe à des valeurs données (`guides`), et une valeur peut être éclairée
  de bas en haut (`highlighted`). `UiWorld::plotValueAt` (`Ui.PlotValueAt` en C#) dit quelle valeur
  est sous le pointeur : la barre, ou le point de la ligne le plus proche. En marques (`marks`),
  chaque valeur est une place le long du tracé où se dessine un losange : les clés d'une piste.
- **Zones de texte** : `UiTextArea` rend le texte de son entité éditable sur beaucoup de lignes,
  sans retour à la ligne, en défilant dans les deux sens : notes, console, code d'un outil. Seules
  les lignes en vue sont placées et dessinées ; le monde garde les débuts de lignes, le curseur,
  la sélection et l'annulation de chaque zone. Un outil lui donne les couleurs de morceaux du
  texte, ce qui se dessine derrière les lettres et des lignes marquées
  (`UiWorld::setTextSpans`, `setTextHighlights`, `setTextMarks`).
- **Traits** : `UiLine` dessine une ligne brisée entre des points, en unités depuis le coin haut
  gauche de son élément qu'elle peut quitter, avec une pointe de flèche au bout ou au milieu et la
  fermeture sur le premier point : les liens d'un graphe ou d'un arbre de compétences, un tracé sur
  une carte, le contour d'une zone.
- **Double clic** : deux clics sur le même bouton à moins de 0,4 seconde ; le second compte aussi
  comme un clic (`wasDoubleClicked`). `startEditing` donne le clavier à un champ, son texte
  sélectionné, comme un formulaire à son premier champ.
- **Jeu** : `SystemContext::ui` et `Application::ui()` donnent l'`UiWorld` ; en C#, la classe `Ui`
  offre `WasClicked(action)`, `WasClicked(entity)`, `WasDoubleClicked(action)`,
  `WasDoubleClicked(entity)`, `WasChanged(action)`, `WasSubmitted(action)`, `WasCancelled()`,
  `OpenPopup(entity)`, `OpenPopup(entity, at)`, `ClosePopup`, `IsPopupOpen`, `ContextTarget`, `PlotValueAt`,
  `WasDropped(action)`, `WasDropped(entity)`, `Dropped` (un `UiDrop` : source, cible, type,
  données, endroit), `Carried`, `Hovered`, `Focused`, `EditedField` et `PointerOverInterface`, que le jeu lit
  avant d'agir sur un clic qui lui serait destiné. Les touches restent visibles des systèmes du
  jeu pendant qu'un champ est édité, comme dans Unity et Godot : un système qui répond à une
  touche seule vérifie `ui->isEditing()` (ou `Ui.EditedField`) pour ne pas réagir aux lettres
  tapées.
- **Bac à sable** : la scène `sandbox` ouvre sur un menu principal (Jouer, Réglages, Quitter), avec
  un menu de pause appelé par Échap, avec un sac de six cases dont on glisse les objets d'une case
  à l'autre (un objet lâché sur une case occupée échange sa place), et un HUD qui montre le score
  et le temps. L'écran des
  réglages montre un champ de nom, un mot de passe, un curseur de volume dont l'étiquette est liée
  à sa valeur, une case « plein écran », une liste déroulante de la difficulté (gardée dans les
  réglages du joueur), des infobulles sur ces trois contrôles, et un panneau d'aide en neuf parts
  (`textures/panel.png`, 64 pixels) qui contient une liste de texte riche défilant à la molette.
  Tout suit le thème `ui/sandbox.dvxtheme`, et `code/Menu.cs` lit les actions. Un clic sur
  l'interface ne capture plus la souris, et les touches du bac à sable (N, C, Tab, Échap) se
  taisent pendant la saisie.

### Traductions

Jalon 62, comme la localisation de Godot.

- **Tables** : une table de traductions est un fichier `.csv`, importé en asset `Translation` (type
  16) : la première colonne tient les clés, les suivantes une langue chacune (`en`, `fr`, `pt_BR`,
  `zh_Hant`… ; `fr-fr` s'écrit `fr_FR`). Les colonnes dont le nom commence par `_` sont des notes,
  laissées de côté ; une ligne sans clé est sautée, et une clé écrite deux fois garde sa première
  ligne. Dans les messages, `\n`, `\t` et `\\` valent un saut de ligne, une tabulation et une barre
  oblique inverse. Le séparateur se devine sur la première ligne : la virgule, le point-virgule que
  les tableurs écrivent en français, ou la tabulation ; l'option d'import `delimiter` le fixe. Une
  colonne qui ne nomme pas une langue fait échouer l'import plutôt que d'être prise pour une. Le CSV
  s'ouvre dans un tableur ; le format PO (gettext) viendra plus tard.
- **Recherche** (`asset::Localization`) : toutes les tables du projet sont fusionnées, dans l'ordre
  de leurs noms ; un message manquant dans l'une est pris dans la suivante. Une clé se cherche dans
  la langue montrée, puis dans la **langue de repli** du projet ; sans message, la clé s'affiche
  telle quelle, si bien qu'un texte qui n'est pas une clé reste ce qu'il est. Une langue demandée
  prend la plus proche des tables : elle-même, sa langue de base (`fr` pour `fr_CA`), ou la même
  langue d'une autre région. `translate(clé, valeurs)` remplace chaque `{nom}` par sa valeur ;
  `{{` et `}}` écrivent des accolades. Rien n'est traduit tant qu'aucune langue n'est choisie : ce
  que montre l'éditeur avant un aperçu.
- **Interfaces** : comme chez Godot, le texte d'un `UiText` sert de clé et s'affiche traduit quand
  une table l'a, au dessin, sans changer le composant. La case `translate` (cochée par défaut)
  l'empêche, pour un texte que le jeu écrit lui-même (un nom, un score). Les options d'une liste
  déroulante et les infobulles suivent le texte de leur élément ; un champ ne traduit jamais ce qu'on
  y tape, seulement son texte d'attente. La mise en page ne mesure pas les textes : changer de langue
  ne déplace rien.
- **Langue du jeu** : au lancement, celle que le joueur a choisie (`PlayerSettings::language`,
  gardée dans `settings.dvx`), sinon la première langue préférée du système que les tables ont
  (`Platform::preferredLanguages`, `SDL_GetPreferredLocales`), sinon la langue de repli. Une langue
  que le code choisit pendant le jeu devient celle du joueur. Joué depuis l'éditeur, le jeu prend la
  **langue de test** du projet quand elle est réglée.
- **Code** : `SystemContext::localization` et `Application::localization()` en C++ (`translate`,
  `setLanguage`, `languages`) ; en C#, la classe `Localization` : `Language` (lu et écrit),
  `Languages`, `FallbackLanguage`, `Tr("CLÉ")`, `Tr("SCORE", ("points", 12))` et `LanguageName("fr")`
  (« Français », le nom d'une langue en elle-même, pour un menu de langues). L'API des jeux passe à
  19, l'amorce C# à 22.
- **Polices** : une police cuit, en plus de l'alphabet latin, tous les caractères qu'écrivent les
  tables du projet, et les noms de leurs langues en elles-mêmes : le russe, le grec ou le japonais
  s'affichent sans réglage, et l'atlas ne grossit que de ce qui sert (plus large, 2048 à 8192
  pixels, pour les milliers de caractères du chinois ou du japonais, qui ne sont pas crénés). Les
  tables sont des dépendances de l'import des polices (`Importer::readsTranslations`) : une table
  modifiée, ajoutée ou retirée fait recuire les polices.
- **Export** : les tables partent toujours avec le jeu, puisque n'importe quel texte peut être une
  clé.
- **Éditeur** : le panneau **Translations** (en bas, *Editor > Panels*, ou double-clic sur un
  `.csv`) montre une table comme un tableur : les clés en lignes, les langues en colonnes, dans une
  liste virtuelle (`UiVirtualList`) aux colonnes de `UiTable`. Un clic sur une case l'édite en
  place ; Entrée valide et descend à la case du dessous, Échap annule ; un clic sur l'en-tête d'une
  colonne change son code de langue. Les cases manquantes sont teintées et comptées dans l'en-tête ;
  *+ Key* ajoute une clé, *+ Language* une colonne (les langues courantes, une autre, ou des notes),
  *Missing* ne garde que les clés incomplètes, le filtre cherche dans toutes les cases. Le menu d'une
  ligne la monte, la descend ou la supprime, celui d'un en-tête retire la colonne. Chaque changement
  réécrit le fichier (en gardant son séparateur et sa marque UTF-8), annulable par Ctrl+Z et Ctrl+Y
  quand le panneau a le clavier ; un fichier changé ailleurs, par un tableur, est relu. L'inspecteur
  d'un `.csv` donne ses langues et ce qui manque à chacune, et le séparateur. *Create New* propose
  *Translation Table* ; *Project Settings > Localization* règle la langue de repli et la langue de
  test ; le bouton de langue de la barre de la vue (en 2D, ou en 3D quand les interfaces s'y
  montrent) prévisualise les interfaces dans une langue, comme *Preview Translation* de Godot.
- **Bac à sable** : ses textes, écrits en français, sont les clés de `translations/sandbox.csv`,
  qui les donne aussi en anglais (à la façon de gettext) ; l'écran des réglages a une liste des
  langues, chacune nommée en elle-même, et la dernière sauvegarde se décrit par `Localization.Tr`.

### Gameplay

- **Modèle** : les données du jeu sont des **composants** réfléchis (sauvegardés, éditables dans
  l'inspecteur), sa logique des **systèmes** : des fonctions `void (SystemContext&)` qui
  parcourent la scène. Tout l'état vit dans la scène, si bien que la copie jouée et le
  rechargement ne perdent rien ; un système ne garde pas d'état dans des variables.
- **Module de jeu** : une bibliothèque partagée, écrite en C++ contre `devex/runtime/Game.hpp`, dont
  le point d'entrée `DEVEX_GAME_MODULE(game)` enregistre composants et systèmes. Il exporte aussi
  la version de l'API (`gameApiVersion`) : un module compilé pour une autre version est refusé.
- **Systèmes** : quatre phases, `Start` (au lancement du jeu : Play dans l'éditeur, démarrage du
  lecteur), `FixedUpdate` (au pas fixe), `Update` (à chaque frame) et `LateUpdate` (après
  l'animation et l'interpolation physique). Dans une phase, les systèmes
  s'exécutent par `order` croissant puis dans l'ordre d'enregistrement, après les fonctions
  virtuelles de l'`Application`. `SystemContext` donne la scène, les entrées, la fenêtre, les
  assets, la physique, l'audio, la durée du pas ou de la frame ; `quitRequested` termine le jeu (arrête Play
  dans l'éditeur). Chaque pas `FixedUpdate` est suivi d'un pas de physique.
- **Projet** : le dossier `code/` d'un projet est un projet CMake (`find_package(Devex CONFIG)`,
  `devex_add_game_module(SOURCES …)`) ; *Code > Create game code* en crée un avec un composant
  et un système d'exemple. *Create New > Script > C++* prépare aussi le projet, avec un point
  d'entrée minimal si aucun n'existe, puis démarre son suivi et sa compilation. Un projet contenant
  des `.cpp`, `.cc` ou `.cxx` sans CMake est réparé à l'ouverture ; un premier fichier ajouté par
  un IDE est détecté par le suivi du code. Le CMake généré découvre récursivement les sources et
  en-têtes avec `CONFIGURE_DEPENDS`, en excluant dossiers cachés, `bin`, `obj`, `build`, `out`,
  `CMakeFiles` et `cmake-build-*`. Les versions générées intactes du `CMakeLists.txt` sont mises à
  jour ; les versions personnalisées et toutes les sources existantes sont conservées. Le
  contexte local pour l'IDE est écrit séparément dans `.devex/code/DevexProject.cmake`, inclus
  par le projet généré : `Devex_DIR` et la configuration servent de valeurs par défaut, sans
  remplacer des options CMake explicites. Les écritures identiques ne changent pas les dates des
  fichiers et ne déclenchent pas de recompilations en boucle. `Devex_DIR` désigne `cmake/` du dossier de build du moteur ou d'un moteur
  installé, où `DevexConfig.cmake` décrit `Devex::Engine` (bibliothèque, en-têtes, GLM, définitions)
  et impose la configuration du moteur ; `devex_add_game_module` vient de `DevexGameModule.cmake`,
  partagé par les deux. Le module est produit dans
  `.devex/code/<configuration>/builds/<UUID>/bin/Game.dll` ; `active-build.txt` désigne la
  dernière compilation réussie. Les anciens caches directement dans `<configuration>/bin`
  restent détectés et sont reconstruits à l'ouverture.
- **Compilation par l'éditeur** : l'éditeur surveille `code/` (toutes les 500 ms) et, 300 ms
  après la dernière modification, compile en arrière-plan : un script lance `vcvars64` trouvé
  par vswhere (sauf si l'environnement a déjà le compilateur), configure le dossier de build si
  besoin, puis `cmake --build`. Sous Linux (jalon 59), un script `sh` fait de même avec CMake et
  Ninja, et donne à CMake le compilateur du moteur (`DEVEX_CXX_COMPILER` du paquet, `g++-14`) quand
  la machine l'a ; les diagnostics de GCC (`fichier:ligne:colonne: error:`) sont lus comme ceux de
  MSVC. Les instantanés des sources partent du plus ancien instant possible : l'origine de
  l'horloge des fichiers de libstdc++ est en 2174, après tout fichier, et un instantané parti
  d'elle faisait croire les sources toujours plus récentes que le module, et jamais modifiées. Erreurs et avertissements du compilateur vont dans la console ;
  *Code > Build game code* (Ctrl+B) relance une compilation, et la barre de menus indique
  l'état (compilation, prêt, échec avec la première erreur en infobulle).
- **Mise à jour du moteur** : le cache mémorise l'API, le paquet CMake du moteur et sa bibliothèque.
  Un moteur différent ou reconstruit déclenche une recompilation même si les sources du jeu n'ont
  pas changé. Le nouveau cache évite les fichiers de symboles anciens ou verrouillés ; après une
  erreur `LNK1201`, une seule nouvelle tentative est faite dans un autre cache. Le pointeur vers
  le module et son empreinte ne sont publiés, atomiquement, qu'après réussite. L'accueil affiche
  *Code update required* et propose *Update & Edit* ; Run y attend la mise à jour, et Play reste
  indisponible tant que le code n'est pas prêt. Les sources et les données des scènes sont conservées.
- **Ouverture d'un projet** (jalon 82) : quand son code compile à l'ouverture (nouveau moteur,
  sources changées, jamais compilé), ses scènes attendent qu'il soit chargé, comme Unity compile
  les scripts avant d'ouvrir une scène. Elles s'ouvraient avant, gardaient chaque composant du jeu
  en texte (une ligne de journal par composant), puis les remettaient en place quelques secondes
  plus tard. Un dialogue *Opening Sandbox* dit ce qui compile (C++ puis C#), depuis combien de
  temps, la part faite d'après les étapes que compte Ninja (« [1/3] »), et la dernière ligne du
  compilateur ; *Open Now* ouvre les scènes sans attendre, à l'ancienne. Si la compilation échoue,
  elles s'ouvrent avec l'erreur. Le C# n'est plus chargé périmé puis rechargé : un assemblage à
  recompiler l'est avant d'être chargé. Le journal dit d'où vient l'ouverture (ligne de commande,
  gestionnaire de projets), pourquoi le code recompile, et le temps de chaque étape : « Sandbox is
  open after 8.4 s: 8.3 s for its game code, 2 scenes opened in 0.04 s ». Une scène qui garde des
  composants de types inconnus le dit en une ligne qui les nomme. `--screenshot` et `--profile`
  attendent aussi la fin de la compilation.
- **Chargement et rechargement** : le runtime charge le module d'un projet à son ouverture, avant
  la première scène, depuis une **copie** (`.devex/code/modules`) pour que l'original puisse être
  recompilé. Quand une nouvelle build apparaît (compilée par l'éditeur ou par un IDE), il
  **libère** chaque scène (édition et copie jouée) : les composants des types du module y sont
  conservés en texte et les pools créés par son code détruits (ceux des types du moteur sont
  recréés aussitôt) ; puis il décharge le module, charge la nouvelle build et **restaure** les
  composants, champs ajoutés ou retirés compris. Une partie en cours continue. Le cache des
  préfabs est vidé juste avant le déchargement : les instances telles que leur préfab les fait,
  qu'il garde en scènes pour l'inspecteur et l'écriture des scènes, contiennent elles aussi des
  pools du module, et les détruire après appelait du code déchargé (l'éditeur plantait en
  fermant un projet après avoir montré une instance d'un préfab à composant du jeu).
- **Lecteur** : `devex-player Projet.dvxproj` ouvre la scène de démarrage du projet (*Set as
  startup scene* dans le panneau Assets, sinon la première scène) avec son module de jeu, sans
  éditeur ; il compile d'abord le code s'il est périmé (voir *Journal et plantages*).
- **Exceptions des systèmes** : une exception qui sort d'un système C++ est notée en erreur avec
  son nom, et les systèmes suivants tournent, comme ceux du C# et comme dans Unity (dans l'éditeur,
  le lecteur et les jeux exportés). Elle sortait auparavant jusqu'à `std::terminate`.
- **Limites** : un plantage du code du jeu n'arrête plus l'éditeur, mais la partie (voir *Journal et
  plantages*) ; les variables globales d'un module sont perdues au rechargement.

### Gameplay en C#

- **Deux langages, un seul moteur** : un projet peut être écrit en C++, en C#, ou dans les deux à
  la fois. Le C++ n'a rien perdu : les composants et systèmes d'un module de jeu fonctionnent comme
  avant, et le C# s'ajoute à côté. Dans une frame, les phases s'exécutent d'abord pour le module
  C++, ensuite pour le code C#.
- **Modèle** : une classe qui dérive de `Devex.Component` est un composant du moteur. Ses champs
  publics sont sauvegardés dans les scènes et édités dans l'inspecteur ; `Start`, `Update(delta)`
  `FixedUpdate(delta)` et `LateUpdate(delta)` sont ses comportements. `Entity.WorldMatrix`
  donne la matrice monde courante (`System.Numerics.Matrix4x4`), interpolée pendant `LateUpdate` :
  une caméra enfant utilise l'inverse de celle de son parent pour convertir sa position monde
  en `Transform.Position` locale. Un **système** est une méthode statique marquée
  `[GameSystem(SystemPhase.Update)]`, qui prend la scène (ou rien) et voit toutes les entités ;
  les systèmes d'une phase tournent après les composants de cette phase, par `Order` croissant.
- **Le moteur possède les données** : chaque composant C# devient un *type décrit à l'exécution*
  (`scene::DynamicComponentLayout`) — nom, champs, décalages calculés comme ceux d'un composant
  C++. Les valeurs vivent donc dans la scène, pas dans l'objet C#, si bien que les scènes, les
  préfabs, l'annulation, l'inspecteur et la copie jouée les traitent exactement comme les
  composants C++. Au **début de chaque phase**, le runtime copie les champs de tous les composants
  dans leurs objets C# (délégués compilés une fois par champ, arbres d'expression) ; le code du jeu
  change ensuite librement ses objets et ceux des autres composants (`entity.Get<Door>().Open =
  true`) ; à la **fin de la phase**, tout est recopié dans la scène. Un composant neuf part des
  valeurs que la classe C# donne à ses champs (`public float Speed = 1.0f;`) : le moteur les
  demande au runtime quand il ajoute le composant, pas quand il le copie.
- **Objets C#** : un par composant, créé quand la phase le rencontre et gardé tant qu'il existe ;
  ses champs non enregistrés (privés, `[Hidden]`) durent donc d'une frame à l'autre. Une nouvelle
  partie (Play, changement de scène) les recrée tous. `Start` est appelé une fois, avant tout le
  reste pour ce composant.
- **Types de champs** : `bool`, `int`, `uint`, `float`, `string`, `Vec2`, `Vec3`, `Vec4`, `Quat`,
  `Uuid`, `AssetId`, `Entity` (enregistré comme référence d'entité) et les énumérations à valeurs
  `int`, ainsi que des `List<T>` de ces types sauf `bool`. Un champ public d'un autre type est
  signalé et n'est pas enregistré. Les attributs `[Angle]` (degrés dans l'inspecteur,
  radians dans le code), `[Color]`, `[PhysicsLayer]`, `[AssetType("mesh")]` et `[Hidden]` donnent
  les mêmes indications que la réflexion C++. `WalkSpeed` est enregistré `walk_speed`, comme un
  champ C++.
- **API** : `Entity` (nom, vie, `Transform` par référence, hiérarchie, destruction, `Get`, `Has`,
  `Add`, `Remove`), `Scene` (dont `Scene.Current`), `Input` (clavier par position physique,
  souris, capture), `Time` (`Delta`, `Elapsed`, `Frame`), `Screen`, `Log`, `Game` (`Quit`,
  `LoadScene`), `Assets.Find("res://...")`, `Prefabs.Instantiate`, `Physics` (`Raycast`,
  `SphereCast`, `OverlapSphere`, forces, couples et impulsions, `Contacts`), `Audio` (sources,
  lectures ponctuelles 2D ou spatialisées, volumes des groupes), `Animation` (lecture des clips,
  fondu, pause, position dans le clip).
- **Composants C++ vus du C#** : ceux du moteur comme ceux du module C++ du jeu sont atteints par
  des **vues** générées de leur réflexion : `ref var light = ref ...` n'est pas nécessaire, la vue
  est une `ref struct` sur la mémoire du composant dont les propriétés lisent et écrivent les
  champs sur place (`entity.Get<PointLight>().Intensity = 900;`), chaînes, entités et listes
  compris (`NativeList<T>`, `NativeStringList`, `NativeEntityList`). Une vue ne se garde pas au-delà
  de l'appel : c'est une `ref struct`, le compilateur l'interdit dans un champ. `Get`, `Has`, `Add`
  et `Remove` servent aux deux sortes de composants, choisies par les contraintes génériques.
  Les vues du moteur sont générées **au build du moteur** par `devex-bindgen` et compilées dans
  `Devex.Managed` ; celles du jeu **par l'éditeur** à chaque chargement du module C++, dans
  `.devex/code/csharp/generated`, que le projet C# compile, et le C# est alors recompilé. Chaque vue
  porte l'empreinte de la disposition de son type (nom, taille, champs, décalages), comparée à
  celle du moteur qui tourne au premier accès : une vue périmée lève une exception au lieu
  d'écrire au mauvais endroit.
- **Collisions** : juste avant `Update`, le runtime appelle `OnCollisionEnter`,
  `OnCollisionExit`, `OnTriggerEnter` et `OnTriggerExit(Entity other)` sur les composants C# des
  deux entités d'un contact (l'entité du corps : celle du `RigidBody` ou du collider), pour les
  contacts des pas de physique de la frame. `Physics.Contacts` les donne tous aux systèmes.
- **Hébergement de .NET** : le moteur charge `hostfxr` à l'exécution et démarre `Devex.Managed.dll`
  (à côté de l'exécutable, dans `bin/managed`), sans dépendance de compilation vers .NET. Les
  tables de fonctions sont échangées une fois (`[UnmanagedCallersOnly]` côté C#, pointeurs de
  fonctions côté moteur) : aucun marshalling, les chaînes passent en UTF-8. Sans .NET installé, le
  moteur démarre normalement et signale simplement que le C# est indisponible.
- **Compilation** : le dossier `code/` d'un projet accueille les `.cs` ; l'éditeur écrit lui-même
  le `Game.csproj` (assembly `Game.Scripts`, référence à `Devex.Managed`) et lance `dotnet build`
  en arrière-plan 300 ms après la dernière modification, comme pour le C++. Les erreurs vont dans
  la console et l'état apparaît dans la barre de menus.
- **Rechargement à chaud** : l'assembly du jeu est chargée dans un `AssemblyLoadContext`
  *collectible*, depuis une **copie** (dossier temporaire par processus et par chargement, avec ses
  symboles), pour que le SDK puisse réécrire le fichier et que les débogueurs trouvent le `.pdb`.
  À chaque nouvelle build, les composants sont conservés en texte dans les scènes, les types
  désenregistrés, le contexte déchargé, puis tout est restauré — même mécanique que le C++, partie
  en cours comprise. Les **champs non enregistrés** des objets C# sont conservés par nom quand
  leur type ne vient pas de l'assembly du jeu (nombres, `Vec3`, `List<Entity>`...), et `Start`
  n'est pas rappelé : une partie continue sans à-coup. Les champs statiques sont perdus.
- **Erreurs** : une exception d'un composant ou d'un système est attrapée et écrite une fois avec
  sa pile, fichier et ligne compris ; ses répétitions sont comptées (un message toutes les 100).
  Les autres composants continuent.
- **Débogage** : *Project > C# Debugging...* donne le numéro du processus et la marche à suivre
  pour s'attacher depuis Visual Studio, Rider ou VS Code (code .NET) ; les points d'arrêt suivent
  le code à chaque rechargement. Avec *Wait for a debugger when Play starts*, Play attend qu'un
  débogueur soit attaché avant de lancer le jeu (Stop annule).
- **Fichiers de code dans l'éditeur** : le panneau FileSystem montre le dossier `code/` (les
  dossiers de build sont masqués) ; cliquer un fichier ouvre le panneau **Text Editor**, à
  onglets, ancrable ou flottant dans la fenêtre principale. Police mono, sélection, copier-coller,
  annulation/rétablissement du champ actif, position ligne/colonne, **Ctrl+S**, Save All,
  Reload et ouverture dans l'IDE externe. Les scripts enregistrés sont recompilés automatiquement.
  **Editor > Panels > Text Editor** rouvre le panneau ; le masquer conserve les fichiers ouverts.
  **Ctrl+O** ouvre un fichier texte et **Ctrl+W** ferme l'onglet lorsque ce panneau a le focus.
- **Écrans principaux** : le centre de la fenêtre montre un **écran** à la fois, choisi au milieu
  de la barre de menus comme dans Godot : **2D** et **3D** (le viewport, vu de face ou en
  perspective) et **Script** (l'éditeur de texte) partagent le nœud central du dock, sans barre
  d'onglets — l'écran choisi est le seul ouvert, si bien qu'il remplit le centre. **Ctrl+F1**,
  **Ctrl+F2** et **Ctrl+F3** les appellent. 2D et 3D ont chacun leur vue de la scène (centre et
  zoom en 2D, pivot, orientation et distance en 3D), gardées par onglet dans
  `.devex/editor.dvx`. L'éditeur suit ce qu'on ouvre : un fichier montre Script ; une scène, un
  changement d'onglet, F5 ou un changement de type montrent l'écran du type de la scène. Les
  panneaux autour (hiérarchie, inspecteur, FileSystem, sortie) ne bougent pas d'un écran à
  l'autre.
- **Coloration syntaxique** : `InputTextMultiline` ne colore pas son texte. Le champ est donc rendu
  avec une couleur de texte transparente, et le panneau **dessine lui-même** les jetons colorés et
  le curseur par-dessus, en mesurant les positions avec la police du champ ; la sélection reste
  celle d'ImGui. Le champ a la taille de tout le fichier et c'est le panneau qui défile, si bien
  que les marges et les marqueurs se placent sans suivre un défilement interne. Seules les lignes
  visibles sont analysées, à partir d'un index des débuts de ligne reconstruit à chaque édition.
  L'analyseur (`CodeHighlight`) reconnaît C++, C#, CMake, JSON et le format texte `.dvx*`, avec
  mots-clés, types, chaînes, nombres, directives et commentaires, y compris les blocs `/* */` qui
  traversent les lignes. Les couleurs viennent du thème et suivent le mode clair ou sombre.
- **Écran Script** : à gauche du texte, la liste des fichiers de code du projet (filtrable, un clic
  les ouvre) et, en dessous, ce que le fichier ouvert déclare — types, fonctions, ou sections pour
  un fichier `.dvx*` — qui amène à la ligne d'un clic. La lecture des symboles se fait par la forme
  des lignes (mots-clés, parenthèses, fins de ligne) : elle suffit pour naviguer et se trompe sur
  les mises en forme inhabituelles. Les filtres raccourcissent leur libellé selon la largeur
  disponible (puis gardent seulement la loupe si nécessaire), avec une infobulle complète. Les
  placeholders, le texte saisi, la sélection et le curseur restent coupés aux limites intérieures
  des champs lors du redimensionnement.
- **Confort d'édition** : marge des numéros de ligne, surlignage de la ligne courante, **Ctrl+F**
  (recherche, compte des occurrences, sensibilité à la casse, F3 pour la suivante), **Ctrl+H**
  (remplacement, un par un ou tous), **Ctrl+G** (aller à la ligne), **Ctrl+/** (puis **Ctrl+K**, commenter ou
  décommenter les lignes de la sélection), indentation conservée à la nouvelle ligne (et augmentée
  après `{`, `(` ou `:`), **Tab** qui insère quatre espaces, et retrait des espaces en fin de ligne
  à l'enregistrement. Comme ImGui possède les caractères pendant l'édition, ces changements passent
  par une file d'éditions appliquées dans le rappel du champ.
- **Autocomplétion** : à partir de deux caractères, une liste propose les mots-clés du langage, les
  **noms que le moteur connaît** (composants et champs de la réflexion, types de l'API C# ou C++) et
  les identifiants déjà écrits dans le fichier, chacun avec son origine. Les flèches choisissent,
  **Tab** ou **Entrée** insèrent, **Échap** ferme, et un clic prend l'entrée. Le popup s'approprie
  ces touches le temps qu'il est ouvert, pour ne pas déplacer le curseur en même temps. Cette
  aide locale sert de secours lorsque le service de langage est indisponible.
- **Services de langage (2026-11-04)** : client LSP stdio facultatif, une session C# et une
  session C++ par projet, avec csharp-ls et clangd détectés ou un exécutable configuré. Les
  buffers non sauvegardés sont synchronisés par changements incrémentaux UTF-16 quand le
  serveur les accepte. Complétion avec éditions et imports, diagnostics versionnés, hover,
  définitions, références et formatage. Les transferts sont non bloquants et bornés ; un
  serveur en panne ne relance ni compilation ni sauvegarde. Le contexte C# est Game.csproj,
  celui de clangd est la base de compilation générée dans `.devex/code/`. Réponses obsolètes
  ignorées, sessions arrêtées au changement de projet. Le protocole et le client utilisent
  nlohmann-json pour JSON ; aucun serveur de langage n'est une dépendance de l'exécutable
  exporté. Détails et raccourcis dans [script-editor.md](script-editor.md).
- **Erreurs de compilation** : les sorties des compilateurs C++ et C# sont analysées
  (`file(ligne,colonne): error CODE: message`, ainsi que la forme `fichier:ligne:colonne:` de
  clang) et remontées à l'éditeur, qui marque la ligne dans la marge, souligne le code fautif et
  montre le message au survol. Les compilateurs sont lancés avec `VSLANG=1033` et
  `DOTNET_CLI_UI_LANGUAGE=en` : sans cela, une installation localisée écrit ses diagnostics dans la
  langue du système et ni la console ni la marge ne les reconnaissent.
- **Racine du projet** : `res://` représente le dossier contenant le `.dvxproj`, sans dossier
  physique `res`. FileSystem regroupe le fichier de projet, `assets/` et `code/` sous cette racine.
  Un nouveau projet crée `assets/` et `code/` ; ce dernier reste vide jusqu'à la création du code.
  Le dossier seul ne déclenche aucune compilation. Le C++ utilise `code/CMakeLists.txt`, préparé
  au premier script C++ ou à la découverte de sources natives existantes, et le C#
  les `.cs` de `code/` et de ses sous-dossiers ; les fichiers en dehors de `code/` ne participent
  pas automatiquement au gameplay. Les anciens projets sans ce dossier restent utilisables.
- **Édition des fichiers Devex** : le menu contextuel des assets propose **Edit as Text** et
  **Edit Import Metadata** (`.dvxmeta`) ; le fichier `.dvxproj` apparaît aussi dans FileSystem.
  Double-cliquer une scène conserve son ouverture dans le viewport ; un `.dvxmat` s'ouvre en
  texte, un `.dvxshader` dans l'éditeur de texte de Devex, qui montre ses erreurs. Les fichiers UTF-8 jusqu'à 2 Mio sont acceptés ; BOM et fins de ligne LF/CRLF sont
  conservés. La sauvegarde remplace le fichier atomiquement et refuse d'écraser une version
  modifiée sur disque. Fermer/recharger un fichier modifié, changer de projet ou quitter demande
  Save / Don't Save / Cancel. Une scène enregistrée en texte est validée puis actualisée dans
  son onglet ; ses modifications graphiques non enregistrées et le mode Play bloquent cette
  sauvegarde. Les réglages du projet sont validés puis relus sans réécrire le texte saisi.
  Cette première version ne propose ni coloration syntaxique, ni autocomplétion.
- **Créer un script** : *Add Component > New Script…* demande un nom et le langage (C# par défaut),
  écrit le fichier dans `code/`, l'ouvre dans Text Editor et, dès que la compilation aboutit, ajoute le
  composant à l'entité sélectionnée (une commande annulable). Un composant C++ créé ainsi doit
  encore être enregistré à la main dans le module (`game.component<T>();`).
- **Jeux exportés** : un projet qui contient du C# emporte son runtime .NET. L'export publie
  `managed/` en autonome (`dotnet publish --self-contained`, environ 80 Mo) avec
  `Devex.Managed.dll` et `Game.Scripts.dll` ; le moteur préfère alors le `hostfxr` livré à côté du
  jeu et démarre par ligne de commande (`hostfxr_initialize_for_dotnet_command_line`). Rien n'est à
  installer sur la machine du joueur ; un jeu en C++ seul n'emporte rien de tout cela. Le C# de
  l'export est compilé à part (`.devex/export/csharp`) contre le `Devex.Managed` de la build du
  moteur choisie, avec des vues des composants C++ générées par le `devex-bindgen` de cette build
  à partir du module compilé pour elle : les dispositions diffèrent entre Debug et Release
  (`std::string`, `std::vector` avec MSVC).
- **Un seul .NET par processus** : le runtime .NET ne se décharge pas ; l'hôte démarre une fois et
  chaque `ManagedGame` s'y branche avec ses tables de fonctions, versionnées pour qu'un
  `Devex.Managed.dll` d'une autre build soit refusé.
- **Limites** : un composant qui lève une exception finit sa phase dans un état partiel ; pas de
  listes de structures ni de dictionnaires dans les champs ; les vues C++ ne connaissent que les
  champs réfléchis ; le changement de phase copie tous les champs de tous les composants C# (à
  surveiller pour des milliers de composants) ; la compilation demande le **SDK .NET 10**.
  `Devex.Environment` (le composant `Environment`) masque
  `System.Environment` dans le code qui importe les deux espaces de noms.

### Parité du C# et du C++

Jalon 84. Ce qu'un jeu fait en C++, il le fait en C# : le code C++ d'un jeu est lié au moteur entier,
le C# ne voit que ce qui lui est exposé, ce que cette table suit. Chaque nouveauté donnée au C++ d'un
jeu (le `SystemContext`, un monde, un composant) l'est aussi au C#, dans le même jalon.

| Besoin du jeu                         | C++ (`SystemContext`, moteur)                        | C#                                               |
|---------------------------------------|------------------------------------------------------|--------------------------------------------------|
| Composants du moteur et du jeu        | les types eux-mêmes                                   | vues générées (`entity.Get<PointLight>()`)       |
| Entités qui ont un composant          | `scene.view<RigidBody, BoxCollider>()`                | `Scene.EntitiesWith<RigidBody, BoxCollider>()`, `Scene.Components<T>()` |
| Hiérarchie, transformations           | `scene::Scene`                                        | `Entity`, `Scene`                                |
| Entrées et actions                    | `context.input`, `context.actions`                    | `Input`                                          |
| Fenêtre                               | `context.window`                                      | `Screen` (taille, titre, plein écran, état, échelle) |
| Physique 3D et 2D                     | `context.physics`, `context.physics2d`                | `Physics` (dont `RaycastSolid`), `Physics2D`     |
| Navigation                            | `context.navigation`                                  | `Navigation`                                     |
| Sons                                  | `context.audio`                                       | `Audio` (dont `ClipLength`)                      |
| Animations, sprites animés            | `context.animation`                                   | `Animation`, `SpriteAnimations`                  |
| Tweens, coroutines                    | `context.tweens`, `context.coroutines`                | `Tween`, `Coroutine`, `Wait`                     |
| Particules                            | `context.particles`                                   | `Particles` (dont `Gravity`)                     |
| Interfaces                            | `context.ui`                                          | `Ui`                                             |
| Sauvegardes, réglages, traductions    | `context.saves`, `settings`, `localization`           | `Saves`, `PlayerSettings`, `Localization`        |
| Scènes, préfabs                       | `Application`, `scene::instantiatePrefab`             | `Game`, `Prefabs`                                |
| Terrains                              | `runtime::terrainHeightAt`, `raycastTerrain`...        | `Terrains` (`HeightAt`, `NormalAt`, `IsHole`, `Raycast`) |
| Données des assets                    | `context.assets` (`AssetManager`)                     | `Assets.NameOf`/`TypeOf`, `Curves`, `Meshes`, `Textures`, `Sprites` |
| Matériaux, valeurs par objet          | `AssetManager`, composants                            | `Materials`, `InstanceShaderParameters`          |
| Tilemaps                              | `scene::setTile`, `paintTerrain`...                    | `Tilemaps`                                       |
| Profileur                             | `DEVEX_PROFILE_SCOPE`                                 | `Profiler.Scope`                                 |

- **Ce qui reste au C++** : ce qui n'a de sens que lié au moteur : le renderer (un jeu C++ ne le
  touche pas non plus par le `SystemContext`), les mondes eux-mêmes (créer un `PhysicsWorld` à
  part), et la modification des cartes d'un terrain pendant le jeu (que la physique ne suit pas
  encore, dans aucun des deux langages).
- **Requêtes des terrains** : `runtime/TerrainQueries.hpp`, dans le monde, servent les deux
  langages : la hauteur du sol sous un point, sa normale, ses trous et le lancer de rayon, pour un
  terrain ou pour tous ceux de la scène (le plus proche). Au-dessus d'un trou, il n'y a pas de sol.
- **Données des assets** en C# : les sommets (`MeshVertex` : position, normale, UV, tangente) et les
  indices d'un maillage, copiés, et sa boîte ; la valeur d'une courbe ; la taille d'une texture et
  celle d'un sprite avec son pivot ; la durée d'un son ; le nom et le type d'un asset.
- **Table des fonctions** : 22 fonctions de plus pour le C#, à la fin de `NativeApi`, et la version
  de l'amorce passe à 26 des deux côtés ; l'API des jeux passe à 29.

### Code C++

- C++23 obligatoire, C++26 seulement en expérimentation (`DEVEX_CXX_STANDARD`).
- Headers classiques, `#pragma once`, `.clang-format` du dépôt.
- Nommage : types et fichiers en `PascalCase`, fonctions et variables en `camelCase`,
  membres privés `m_camelCase`, macros `DEVEX_UPPER_CASE`, espaces de noms
  `devex::<module>`.
- Erreurs récupérables : `devex::core::Result<T>` (alias de
  `std::expected<T, devex::core::Error>`), créées avec `makeError(code, format, ...)`.
- Bugs de programmation : `DEVEX_ASSERT` / `DEVEX_ASSERT_MSG`, actifs hors Release et
  MinSizeRel ; désactivés, leurs arguments ne sont jamais évalués.
- Journal : `DEVEX_LOG_TRACE` … `DEVEX_LOG_FATAL` avec la syntaxe `std::format` ; un
  message sous le niveau courant n'évalue pas ses arguments.
- Le moteur ne lance pas d'exceptions ; elles restent activées au compilateur pour la STL
  MSVC et Catch2.
- MSVC compile en `/utf-8` : sources et messages sont en UTF-8.
- **Dépendances des en-têtes avec un MSVC localisé** : Ninja lit les en-têtes inclus dans les
  notes `/showIncludes`, reconnues par un préfixe. Sans le pack de langue anglais, ce préfixe est
  traduit (« Remarque : inclusion du fichier : » avec des espaces insécables) dans la page de
  code de la console, que `slangc`, CMake ou vcpkg passent en UTF-8 en cours de build ; et CMake
  n'écrit pas ses règles Ninja avec un préfixe qui n'est pas de l'UTF-8 valide. Sans correction,
  modifier un en-tête ne recompilait rien. `cmake/DevexShowIncludes.cmake` détecte ce cas et fait
  passer le compilateur par un petit lanceur (`cmake/tools/ShowIncludesLauncher.cpp`, compilé à
  la configuration) qui réécrit ces notes avec le préfixe anglais.

### Intégration continue

- **GitHub Actions** (`.github/workflows/ci.yml`) : à chaque push sur `main` ou `ci`, à chaque pull
  request, et à la demande. Deux jobs en parallèle sur `windows-2025`, `x64-debug` et
  `x64-release`, avec les presets du dépôt, Visual Studio 2026 (MSVC 19.51), le SDK .NET 10 pour
  le C#, `slangc` du SDK Vulkan 1.4.350 et Ninja, que l'image ne fournit pas (téléchargé des
  versions publiées). Deux autres sur `ubuntu-24.04`, `linux-debug` et `linux-release`, avec
  GCC 14, Ninja et les en-têtes contre lesquels vcpkg construit SDL3 (X11, Wayland, son), le même
  SDK .NET et le même SDK Vulkan. Un push plus récent sur la même branche annule l'exécution en
  cours. Les actions sont dans leurs versions Node.js 24 (`checkout` v7, `cache` v6, `setup-dotnet`
  v6, `upload-artifact` v7) ; `ilammy/msvc-dev-cmd`, restée sur Node.js 20 et plus maintenue, est remplacée depuis le
  2026-11-28 par une étape à nous, qui lance `VsDevCmd.bat` de Visual Studio et garde ce qu'il change. Le README montre
  l'état de `main` par un badge.
- **Linux** (jalon 57) : GCC 14 et libstdc++ 14, pour C++23 (`std::expected`, `std::format`,
  ranges). Les modules du moteur, des bibliothèques objet réunies dans `libdevex-engine.so`, sont
  compilés en code relogeable (`CMAKE_POSITION_INDEPENDENT_CODE`) : Ubuntu compile par défaut en
  PIE, presque relogeable, si bien que seules les variables `thread_local` le trahissaient.
  `-Wmissing-field-initializers` est coupé pour GCC : les initialisations désignées laissent de
  côté les champs dont la valeur par défaut convient, c'est la façon du moteur de remplir ses
  structures (Clang et MSVC ne le signalent pas). `-Wmaybe-uninitialized` l'est aussi : une fois le
  code optimisé, GCC y soupçonnait des `std::optional` lus après vérification. `-Wdangling-pointer`
  reste, et a trouvé un test qui parcourait un membre d'un `optional` temporaire déjà détruit (la
  flèche d'un temporaire ne prolonge pas sa vie dans une boucle `for`). Une fonction d'une
  bibliothèque partagée se convertit par `reinterpret_cast`. `SharedLibrary::contains` compare la
  bibliothèque qui contient une adresse à la sienne par leur handle (`dladdr`, puis `dlopen` avec
  `RTLD_NOLOAD`), une bibliothèque ouverte par son nom court comme `libc.so.6` n'ayant pas de
  chemin à comparer. Le
  test d'une bibliothèque qui n'est pas un module de jeu charge une petite bibliothèque à lui, plus
  une copie du moteur : sous Linux, les symboles d'une seconde copie se résolvent vers la première,
  et ses initialisations statiques s'enregistraient deux fois. Les tests des processus et des
  bibliothèques tournent sur les deux systèmes (`/bin/sh`, `libc.so.6`). Sans écran, les tests
  qui ne sont pas `[gpu]` passent : la boucle principale tourne sur le pilote vidéo factice de
  SDL. Pour reproduire la CI chez soi sous Windows : Ubuntu 24.04 dans WSL.
- **Moteur installé** (jalon 59) : `cmake --install <build> --prefix <dossier>` (`cmake/DevexInstall.cmake`)
  écrit un moteur qui marche seul, disposé comme un build : `bin/` (éditeur, lecteur,
  `devex-bindgen`, bibliothèques, `resources/`, `shaders/`, `managed/`, et en Release Visual C++ le
  runtime C++ à côté des programmes et dans `redist/` pour les exports), `lib/` (la bibliothèque du
  moteur sous Linux, la bibliothèque d'import sous Windows), `include/` (en-têtes du moteur et de
  GLM) et `cmake/` (`DevexConfig.cmake` dont les chemins partent de sa propre place,
  `DevexGameModule.cmake`, `DevexShowIncludes.cmake`). Sous Windows, les DLL de vcpkg sont celles
  dont les programmes dépendent vraiment (`RUNTIME_DEPENDENCY_SET`), pas tout `bin/`. Sous Linux,
  les programmes trouvent la bibliothèque du moteur par `$ORIGIN/../lib`, dans un build comme une
  fois installés (`CMAKE_BUILD_RPATH_USE_ORIGIN`). Rien n'y renvoie aux sources ni au build d'origine.
- **Téléchargements** : la CI installe ses builds Release et les garde 30 jours en artefacts,
  `devex-windows-x64` (le dossier) et `devex-linux-x64` (un `.tar.gz`, qui garde les droits
  d'exécution), à prendre dans le résumé d'une exécution.
- **Exigences** : les avertissements sont des erreurs (`DEVEX_WARNINGS_AS_ERRORS=ON`), et tous les
  tests passent. Les tags Catch2 deviennent des labels CTest (`ADD_TAGS_AS_LABELS`) : la CI lance
  d'abord `ctest --label-exclude gpu`, puis, sous Linux, les tests `[gpu]` (rendu, éditeur) à part.
  Les machines de GitHub n'ont pas de GPU : sous Windows, ces tests restent à lancer sur les
  machines des développeurs.
- **Exemples de documentation** : `tests/documentation` extrait les blocs complets des sections 5
  et 6 de `KNOWLEDGE.md` par leurs balises `devex-example`. Ils sont compilés dans le build des tests
  (`devex_documentation_examples`) : quatre modules C++ avec les avertissements traités comme erreurs,
  cinq exemples C# et les quatre scripts du guide de démarrage contre les vues de ce build, avec
  nullabilité et avertissements traités comme erreurs lorsque le SDK .NET 10 est installé. Les
  scripts téléchargeables du guide doivent aussi être identiques à ses blocs de code. Modifier
  les documents relance ces vérifications ; les diagnostics renvoient aux lignes de `KNOWLEDGE.md`.
  Un bloc attendu absent, dupliqué ou mal fermé fait échouer la configuration. Les tests du label
  `documentation` chargent
  les modules, vérifient les particules expirées, le saut 2D, la quête après ramassage et la caméra
  à plusieurs fréquences d'images, et construisent le projet CMake montré avec le paquet du moteur.
  Les pseudo-codes explicatifs sont signalés comme tels ; la documentation ne donne plus de gains
  ECS/OOP sans mesure.
- **Lecteurs face aux fichiers corrompus** : les tests `corrupt` refusent tous les préfixes tronqués
  d'un terrain et d'un maillage, les compteurs démesurés et les nombres invalides ; 512 mutations
  déterministes par lecteur vérifient aussi les terrains, maillages et scènes dans chaque build de
  CI. Une entrée acceptée doit pouvoir être écrite puis relue. Le preset Linux `linux-fuzz` ajoute
  trois cibles libFuzzer, avec les lecteurs instrumentés par la couverture, ASan et UBSan. Les
  corpus de départ utilisent les encodeurs binaires du moteur et quelques scènes textuelles,
  et restent dans le build ; les scènes gardent
  leurs préfabs non résolus, sans lire le disque. Les campagnes longues sont facultatives, et
  chaque défaut reproduit rejoint les tests ordinaires ; commandes dans [fuzzing.md](fuzzing.md).
- **Tests `[gpu]` sur lavapipe** : sous Linux, ils tournent sur lavapipe, le Vulkan de Mesa qui
  dessine sur le processeur (`mesa-vulkan-drivers`, choisi par `VK_DRIVER_FILES`), dans des
  fenêtres sans écran : le pilote vidéo `offscreen` de SDL (`SDL_VIDEO_DRIVER=offscreen`) donne à
  Vulkan une surface sans affichage (`VK_EXT_headless_surface`), sur laquelle le swapchain se crée
  comme ailleurs. `vulkaninfo --summary` ouvre le journal de l'étape, pour le cas où la version de
  Vulkan de lavapipe serait trop ancienne (le moteur demande 1.4). Les 41 tests passent ainsi
  sur une machine sans écran, en un peu plus de cinq minutes en Debug avec la validation ; ils ne
  remplacent pas un vrai GPU, dont les pilotes ont leurs propres défauts, mais ils voient les
  erreurs de validation, les plantages et les images fausses. Pour les lancer ainsi chez soi :
  `SDL_VIDEO_DRIVER=offscreen VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json ctest
  --preset test-linux-debug --label-regex gpu`.
- **Faux succès sous Linux** : depuis leur arrivée (5 octobre 2026), les jobs Linux s'affichaient
  en vert sans avoir jamais construit le moteur : leur étape Build durait de 0 à 1 seconde, et
  l'artefact `devex-linux-x64` pesait 196 octets, une archive vide. Les étapes passent leur sortie
  à `tee`, et le shell par défaut des étapes Linux, `bash -e` sans `pipefail`, ne gardait que le
  statut de `tee`. La configuration s'arrêtait sur libxcrypt, que vcpkg construit pour libmount et
  GLib, et dont les autotools demandent `libltdl-dev`, absent de l'image de GitHub. Les étapes
  Linux tournent maintenant sous `bash -eo pipefail` (`defaults.run.shell: bash`), sauf celle des
  annotations, qui fait de son mieux ; `libltdl-dev` est installé. Avant d'archiver le moteur,
  `scripts/check_engine_package.sh` vérifie qu'il est entier : programmes, bibliothèque du moteur,
  ressources, shaders, `slangc`, C#, paquet CMake, et bibliothèques que `ldd` résout. Il a trouvé
  que `cmake --install` oubliait `bin/slang` : un moteur installé ne compilait pas les shaders des
  projets, ni donc les jeux qui en ont, comme le bac à sable.
- **vcpkg** : un clone **complet** de vcpkg, dont l'historique contient les ports fixés par la
  `builtin-baseline` (un clone partiel lui faisait chercher ces versions pendant l'installation,
  ce qui échouait sur le réseau de la CI). Les paquets construits sont gardés dans le cache de
  GitHub, par configuration et par empreinte de `vcpkg.json` et des ports overlay
  (`cmake/vcpkg-ports`), et sauvés dès la configuration :
  la première exécution construit les dépendances (une dizaine de minutes), les suivantes les
  reprennent ; une exécution complète dure environ un quart d'heure. Sans cache pour cette
  empreinte, celui d'une empreinte précédente est repris (`restore-keys`) : vcpkg nomme chaque
  paquet par l'empreinte de ce qui l'a construit, et ne reconstruit que ceux qui ont changé.
- **Échecs lisibles par tous** : les journaux d'une exécution ne se lisent qu'avec des droits sur
  le dépôt. Chaque étape garde donc ce qu'elle écrit dans un fichier, et une exécution qui échoue
  publie en **annotations d'erreur** la fin des journaux de l'étape en faute : la configuration
  avec vcpkg et le port qu'il n'a pas pu construire, les erreurs du build, ou celles des tests.
  Le résumé de l'exécution les montre, et l'API publique de GitHub les rend. Les journaux
  complets restent en artefacts.
- **Ce qu'elle a déjà trouvé** : la liste des projets cherchait un projet par son chemin tel
  qu'écrit alors qu'elle le range sous sa forme canonique ; un dossier au nom court de Windows,
  comme le dossier temporaire des machines de GitHub (`RUNNER~1`), le manquait.

### Bureaux Linux

- **Le problème** : essayé pour la première fois sur une vraie machine Linux (Ubuntu 26.04, GNOME 50
  sous Wayland), l'éditeur s'ouvrait sans barre de titre, donc sans boutons pour réduire, agrandir
  ou fermer sa fenêtre, et le dock lui donnait une icône générique.
- **Barres de titre** : sous Wayland, le compositeur ne dessine la barre d'une fenêtre que s'il
  offre `xdg-decoration` (KDE, les compositeurs wlroots) ; GNOME ne l'offre pas et laisse chaque
  application dessiner la sienne, ce que SDL fait avec libdecor. Le port `sdl3` de vcpkg coupe
  libdecor (`SDL_WAYLAND_LIBDECOR=OFF`), pour que les bibliothèques de la machine de build ne
  changent pas ce que SDL sait faire. Un **port overlay**, `cmake/vcpkg-ports/sdl3`, déclaré par
  `vcpkg-configuration` dans `vcpkg.json`, reprend celui de la `builtin-baseline` (SDL 3.4.16) et
  l'active : SDL charge `libdecor-0.so.0` au lancement s'il est là, comme il charge Wayland et X11,
  et préfère toujours les décorations du compositeur quand il en offre. libdecor dessine la barre
  avec son greffon GTK (`libdecor-0-plugin-1-gtk`, installé avec le bureau d'Ubuntu), claire ou
  sombre comme le système, sans la couleur du thème de l'éditeur : `Window::setTitleBarColors` ne
  fait rien hors de Windows. Godot fait de même sous Wayland. Le build demande `libdecor-0-dev` et
  échoue sans lui, plutôt que de rendre un éditeur sans barre de titre : SDL ne fait qu'avertir,
  et le port vérifie ce qu'il a trouvé dans son `SDL_build_config.h`. Forcer X11 (XWayland) aurait
  donné la barre de GNOME, mais une image floue avec une mise à l'échelle fractionnaire ; une barre
  de titre intégrée à l'éditeur reste une piste (voir *Apparence*).
- **Extensions X11** : le même port active celles que vcpkg coupe aussi : XInput2 (mouvements bruts
  de la souris pour les caméras, défilement fin du pavé tactile), Xcursor (thème et taille du
  pointeur), XRandR (modes d'affichage et écrans), XFixes (pointeur confiné), XScrnSaver, XShape,
  XSync, Xdbe et XTest, chargées au lancement elles aussi. Elles ne servent que dans une session
  X11. Leurs paquets de développement sont ceux que la CI installait déjà.
- **Nom et icône dans le dock** : GNOME sous Wayland ignore l'icône d'une fenêtre
  (`SDL_SetWindowIcon`) : il prend le nom et l'icône dans l'entrée `.desktop` qui porte l'`app_id`
  de la fenêtre, que SDL tire du nom de l'exécutable (sous X11, la classe de la fenêtre). Au
  lancement, l'éditeur écrit donc `~/.local/share/applications/devex-editor.desktop`
  (`platform::registerDesktopEntry`), qui lance l'éditeur ouvert en dernier, avec l'icône de
  `bin/resources/icons/devex.png`, et ne la réécrit que si elle change. L'éditeur apparaît du même
  coup parmi les applications du bureau, et s'épingle au dock. Hors de Linux, la fonction ne fait
  rien : l'exécutable et la fenêtre portent déjà l'icône. Sous Wayland, l'échec de
  `SDL_SetWindowIcon` n'est plus qu'un message de débogage : c'était un avertissement à chaque
  lancement, compté dans la barre d'état de l'éditeur.
- **Jeux exportés** : les deux à la fois. L'export écrit à côté du jeu `<Jeu>.desktop` (qui lance
  `<Jeu>` trouvé dans le `PATH`, avec l'icône `<Jeu>` du thème) et `<Jeu>.png` (l'icône du projet en
  256 pixels), pour qui installe le jeu : Flatpak, une boutique, ou une copie dans
  `~/.local/share/applications` et `~/.local/share/icons/hicolor/256x256/apps`. Et le jeu s'inscrit
  lui-même à son lancement, comme l'éditeur, avec son chemin et celui de son icône, avant d'ouvrir sa
  fenêtre : un `.tar.gz` décompressé n'importe où montre son nom et son icône dans le dock dès la
  première partie. La case *Linux Desktop Entry* des réglages du projet (*Application*,
  `desktop_entry` de `[window]`, écrit seulement quand il est coupé) l'en empêche, pour un jeu
  qu'une boutique installe. `platform::desktopEntryText` écrit les deux entrées ; le lecteur lancé
  sur un projet, pendant le développement, ne s'inscrit pas. Sous Linux, l'exécutable n'a pas
  d'icône à lui : l'export ne tente plus de la lui donner.
- **Plantages** : voir *Journal et plantages*.

### Android

Décidé le 3 novembre 2026, avant tout code : les jeux s'exportent vers Android, l'éditeur reste sur
le bureau. Ce qui suit est le plan ; chaque étape le précise en l'implémentant.

Mis en pause le 3 novembre 2026, repris le 4. Les étapes 1 à 6 sont faites : un jeu s'exporte depuis
l'éditeur, avec son code C++, et tourne dans l'émulateur. Reste le C#. Rien n'a encore tourné sur un
vrai téléphone : il en faut un en 64 bits et en Vulkan 1.3, pour les textures ASTC, la limite de push
constants et les performances.

- **Rendu** : le même renderer, avec **Vulkan 1.3** comme minimum, sur le bureau aussi. Le code
  exigeait 1.4 (`requiredApiVersion` dans `Vulkan.hpp`) sans utiliser aucune fonction propre à la
  1.4 : les fonctionnalités activées sont de la 1.2 et de la 1.3 (`synchronization2`,
  `dynamicRendering`, `bufferDeviceAddress`, l'indexation des descripteurs,
  `shaderDrawParameters`). Seule `textureCompressionBC`, exigée aujourd'hui, devient facultative :
  les GPU de téléphone ne la lisent pas. Le manifeste déclare `android.hardware.vulkan.version`
  1.3 (`0x403000`), pour que le Play Store écarte les appareils trop anciens. Pas de second
  renderer « mobile » pour l'instant ; les effets lourds (TAA, occlusion ambiante, objectif, bloom)
  devront pouvoir se couper dans les réglages du projet.
- **Textures** : l'export Android recompresse les textures, cuites en BC7 (couleurs) et BC5
  (normales), en **ASTC 4×4**. ASTC LDR est disponible sur les GPU Android ; le package du bureau ne
  change pas. Révisé le 3 novembre 2026 : astcenc, l'encodeur d'ARM, n'est pas dans vcpkg ; c'est
  **basisu**, déjà là pour le BC7, qui encode, et l'ASTC est calculé **à l'export depuis le BC7**
  plutôt qu'à l'import (voir l'étape 4).
- **C#** : pas dans la première version. Le C# est hébergé par hostfxr (`ManagedGame.cpp`), qui
  n'existe pas sur Android, et le code managé s'appuie sur la réflexion. L'export Android commence
  par le moteur et les modules C++, compilés avec le NDK ; le C# vient ensuite, par NativeAOT ou
  Mono, à trancher à ce moment-là (voir *Questions ouvertes*).
- **Construction** : l'éditeur génère un **projet Gradle** dans le cache du projet et appelle
  Gradle. Il faut Android Studio (SDK, NDK, JDK) sur la machine ; en échange, le manifeste, la
  signature, l'APK et l'AAB du Play Store passent par les outils standard. Une seule ABI,
  `arm64-v8a`.

Les étapes, chacune livrable et testée seule :

1. ✅ **Vulkan 1.3 et BC facultatif**, sur le bureau (jalon 92) : `requiredApiVersion` abaissé,
   `textureCompressionBC` activée seulement si le GPU l'offre, une texture BC refusée sinon. Un
   risque est apparu : la prépasse passe 200 octets de push constants, que la 1.4 garantit et la
   1.3 non ; le device doit en offrir 256. Les GPU de téléphone qui n'en offrent que 128 seront
   refusés : s'ils sont nombreux parmi les appareils visés, la prépasse devra lire ces données dans
   un buffer. À mesurer sur un vrai téléphone à l'étape 2.
2. ✅ **Le moteur compilé pour Android** (jalon 93) : preset `android-arm64` (triplet vcpkg
   `arm64-android`, chaîne d'outils du NDK, Android 10 au minimum, `ANDROID_PLATFORM` 29), sans
   éditeur ni tests. Le lecteur y devient `libmain.so`, dont SDL appelle `SDL_main` ; SDL, lié en
   statique, n'est que dans `libdevex-engine.so`, avec ses fonctions JNI. Sans C# sur Android,
   `devex-bindgen` (qui tourne pendant le build) et le projet managé n'y sont pas construits.
   basisu, que vcpkg ne construit pas pour Android, ne sert qu'à l'import, fait sur le bureau :
   sans lui, la compression des textures répond qu'elle n'est pas disponible. Trois adaptations
   du code : la pile d'un plantage est relevée par l'unwinder du NDK (`backtrace()` n'arrive
   qu'avec Android 13), l'horloge des fichiers compte en 128 bits, et la libc++ du NDK n'a pas les
   fuseaux horaires. Le NDK ajoute toujours les informations de débogage : environ 12 Mo de code
   pour 320 Mo de bibliothèque, que Gradle allégera à l'empaquetage. Le job *Android arm64* de la CI
   construit le preset avec le NDK r29, avertissements traités comme des erreurs ; rien ne lance
   encore le moteur sur un téléphone.
   - ✅ **Un APK minimal, avancé avant l'étape 3** pour la tester sur un appareil (décidé le 3
     novembre 2026) : le projet Gradle du lecteur, `apps/player/android/` (plugin Android 9.5.0,
     `minSdk` 29), que le build des presets Android assemble dans `out/build/<preset>/android`
     avec les bibliothèques, la libc++ partagée et les fichiers du moteur ; un jeu y pose son
     package en `app/src/main/assets/game.dvxpak`, et `gradle assembleDebug` fait l'APK. Son
     activité, `DevexActivity`, étend `SDLActivity`, dont les sources Java (SDL 3.4.16) sont dans
     `third_party/sdl-android`. Le moteur est lié à la **libc++ partagée** (`ANDROID_STL`
     `c++_shared`), que le NDK exige quand deux bibliothèques s'échangent des types de la
     bibliothèque standard.
   - **Les appareils** : le premier téléphone essayé, un Galaxy A13 5G (Mali-G57, Android 14),
     fait tourner un Android **32 bits** (`armeabi-v7a`) et n'offre que **Vulkan 1.1**, sans
     `dynamic_rendering` ni `synchronization2`, comme beaucoup de téléphones d'entrée de gamme.
     Les faire tourner demanderait une compilation 32 bits et un second renderer à render passes :
     pas maintenant. Le preset `android-x86_64` sert à **l'émulateur** d'Android Studio, dont le
     Vulkan passe par le GPU du PC ; un vrai téléphone 64 bits en Vulkan 1.3 reste à essayer.
3. **La plateforme Android** :
   - ✅ le package lu dans l'APK, projeté où il est rangé, non compressé
     (`platform::mapAndroidAsset`, `MappedFile::openRegion`, `PackageReader::open` d'une
     projection) ;
   - ✅ les fichiers du moteur (shaders, ressources) extraits par l'activité dans `devex/` du
     stockage interne, une fois par version installée : `executableDirectory()` y mène ;
   - ✅ le journal dans logcat (étiquette `Devex`), les sauvegardes dans le stockage interne ;
   - ✅ les deux variables de garde du gestionnaire de plantages hors du bloc statique de
     stockage des threads (`initial-exec`), que `dlopen` refuse sur Android ;
   - ✅ la surface perdue et retrouvée : en arrière-plan, Android détruit la surface et Vulkan
     répond `VK_ERROR_SURFACE_LOST_KHR`, à l'acquisition ou à la présentation. Le renderer lâche
     alors la swapchain et la surface, saute les images, et retente chaque image d'en créer une,
     ce qui réussit au retour au premier plan. Le jeu ne tourne pas entre-temps : SDL bloque sa
     boucle d'événements et coupe le son tant que l'app est en arrière-plan ;
   - ✅ **le bouton retour, comme dans Godot** (décidé le 3 novembre 2026) : une touche `Back`
     (`key:Back` dans les actions, `Key.Back` en C#), qui ferme le jeu quand aucune action ne
     l'utilise et que le réglage du projet *Android Quit On Back* (`quit_on_back` de `[window]`,
     écrit seulement quand il est coupé) le permet. Le retour d'Android, l'`AC_BACK` de SDL, est
     hors des 256 touches que suit `Input` : il prend la valeur 165, que la page clavier USB laisse
     réservée ;
   - ✅ **le toucher reste une souris émulée** (décidé le même jour), comme le réglage par défaut de
     Godot : SDL fait d'un doigt le clic gauche et le pointeur. Le multi-touch et les commandes à
     l'écran viendront plus tard.
4. ✅ **La cuisson Android** (jalon 95) :
   - les textures BC deviennent **ASTC 4×4** (`TextureFormat::Astc4x4Unorm` et `Astc4x4Srgb`) à
     l'export pour Android (`ExportPlan::platform`, `devex-editor --export … --platform android`,
     qui n'écrit encore que le package) : chaque niveau est décodé, chaque bloc encodé en UASTC
     par basisu puis converti en ASTC (`asset::convertToAstc`). Les normales gardent leurs deux
     canaux en rouge et vert, sans changer les shaders. Une petite perte vient de la double
     compression (plus de 33 dB sur le dégradé des tests). Les textures converties sont gardées dans
     `.devex/android` sous le hachage de leur artefact : le bac à sable s'exporte en 3 s la
     première fois, en 1 s ensuite ;
   - le renderer active `textureCompressionASTC_LDR` quand le GPU l'offre et refuse sinon une
     texture ASTC, une à une, comme le BC ;
   - les shaders des projets étaient déjà du SPIR-V dans le package : `slangc` les compile à
     l'import, et l'appareil n'en a pas besoin ;
   - essayées dans l'émulateur, les textures ASTC s'affichent fausses (caisses grises, terrain en
     blocs), alors que basisu les décode justes sur le PC. Le GPU du PC ne lit pas l'ASTC :
     l'émulateur le décode lui-même. Elles restent à voir sur un vrai téléphone.
5. ✅ **L'export dans l'éditeur** (jalon 99), précisé le 4 novembre 2026 avec l'utilisateur :
   - la plateforme se choisit dans la fenêtre d'export, ses réglages (nom de paquet, version,
     orientation, architectures, format, clé de publication ou non) vivent avec le projet, dans la
     section `export_android` ;
   - les builds du moteur pour Android se trouvent à côté de celui de l'éditeur, comme ceux du
     bureau : `android/` y tient le projet Gradle du lecteur, avec les bibliothèques de son ABI ;
   - l'export copie ce projet dans `.devex/android/gradle`, le remplit (package, bibliothèques,
     icône) et lui dit le reste par `devex.properties`, que `build.gradle.kts` lit. Le wrapper de
     Gradle est versionné ; il est lancé avec le `java` trouvé plutôt que par `gradlew`. Le SDK, le NDK
     et Java se trouvent par l'environnement ou à leurs emplacements habituels : un réglage de
     l'éditeur pour les désigner reste à faire ;
   - **la clé de publication reste sur la machine**, dans `.devex/android-signing.dvx` : chemin, alias et
     mots de passe, en clair à la demande de l'utilisateur, comme Godot le fait, plutôt que redemandés à
     chaque export. `.devex/` y reçoit un `.gitignore` qui l'exclut, quel que soit celui du projet. Sans
     clé de publication, les outils créent et utilisent une clé de débogage ;
   - **un APK pour le seul x86_64 garde ses textures en BC** : l'émulateur les lit, et décode mal
     l'ASTC. Avec arm64, elles passent en ASTC ;
   - **l'installation** est une case de la fenêtre et non un bouton après coup : `adb install` puis
     `am start`, à la fin de l'export ;
   - **l'écran** : l'orientation est celle du manifeste, que `DevexActivity` ne laisse pas SDL changer.
     Le swapchain est créé sans rotation, à la taille de la fenêtre, et le compositeur tourne l'image ;
     c'est simple, mais moins efficace que de dessiner tourné, à revoir sur un vrai téléphone.
6. ✅ **Les modules C++ des jeux** (jalon 99), compilés avec le NDK pour chaque ABI, contre le build
   Android du moteur, dans `.devex/android/code/<abi>` : `GameCodeBuilder::buildForAndroid`. Installés
   sur le disque (`useLegacyPackaging`), ils sont cherchés à côté de `libdevex-engine.so`.
   **Un projet qui contient du C# n'est plus refusé**, décision prise avec l'utilisateur : la fenêtre
   avertit que ses composants C# ne feront rien, et l'export continue, ce qui permet d'essayer un projet
   mixte comme le bac à sable.

Plus tard : le C#, un préréglage de qualité mobile, des commandes tactiles à l'écran. Le Web
demanderait un rendu WebGPU, donc un autre renderer : hors de ce plan.

### Dépendances prévues (vcpkg)

| Bibliothèque          | Usage                | Jalon    |
| --------------------- | -------------------- | -------- |
| SDL3 (feature `vulkan`, port overlay) | fenêtre, entrées | 1 ✅, libdecor et X11 au 70 |
| GLM (header-only)     | maths                | 1 ✅     |
| volk (+ vulkan-headers) | Vulkan             | 2 ✅     |
| VMA                   | mémoire GPU          | 3 ✅     |
| fastgltf              | import glTF          | 3 ✅     |
| Dear ImGui (docking, SDL3) | outils, éditeur | 5 ✅, retirée au 56 |
| basisu (encodeurs BC7, BC5) | compression des textures | 6 ✅ |
| stb (stb_image)       | décodage des images  | 6 ✅     |
| miniaudio             | sortie, mixage et spatialisation audio | 16 ✅ |
| stb (stb_vorbis)      | décodage Ogg Vorbis  | 16 ✅    |
| efsw                  | surveillance des fichiers | 6 ✅ |
| mikktspace            | tangentes            | 7 ✅     |
| meshoptimizer         | niveaux de détail des maillages | 90 ✅ |
| joltphysics (port overlay) | physique        | 11 ✅, 5.7.0 au 2026-11-28 |
| box2d                 | physique 2D          | 37 ✅    |
| recastnavigation      | navigation           | 39 ✅    |
| zstd                  | paquets de jeux      | 13 ✅    |
| FreeType (`imgui[freetype]`) | rendu des polices de l'éditeur | 10 ✅, retirée au 56 |
| FreeType (sans features) | lettres des interfaces à leur taille | 77 ✅ |
| plutosvg              | icônes SVG de l'éditeur | 10 ✅  |
| Catch2                | tests (feature `tests`) | 0 ✅  |

Hors vcpkg :

- **.NET 10** : le SDK compile le code C# des projets et l'assembly `Devex.Managed` du moteur
  (`dotnet` cherché à la configuration, facultatif : sans lui, le moteur se construit et tourne
  sans C#) ; le runtime est chargé à l'exécution par `hostfxr`, jamais lié au moteur ;
- **Slang** est fourni par le SDK Vulkan (`C:\VulkanSDK\1.4.350.0`) ;
- **ufbx** v0.23.1 n'existe pas dans vcpkg : ses deux fichiers (`ufbx.c`, `ufbx.h`) et sa licence
  (MIT ou domaine public) sont versionnés dans `third_party/ufbx` ; le projet CMake active le C pour
  lui. Les fichiers de test FBX et OBJ (`tests/data/fbx`) sont faits par Blender, avec le script
  qui les accompagne ;
- les **polices** Noto Sans (commit `53486ab` de `notofonts.github.io`) et JetBrains Mono (v2.304),
  sous SIL OFL 1.1, et les **icônes** Lucide 1.47.0 (ISC) sont versionnées dans `third_party/fonts`
  et `third_party/lucide` avec leurs licences, copiées avec elles dans `bin/resources`.

CMake trouve vcpkg via la variable `VCPKG_ROOT`, sinon via l'exécutable `vcpkg` du
`PATH` (voir `cmake/DevexVcpkg.cmake`). La version des ports est figée par
`builtin-baseline` dans `vcpkg.json`, sauf celle de `sdl3`, que son port overlay
(`cmake/vcpkg-ports/sdl3`, voir *Bureaux Linux*) copie de la baseline : il se met à jour avec elle,
en reprenant le port de la nouvelle baseline et ses changements. Et sauf `joltphysics`, que son port
overlay (`cmake/vcpkg-ports/joltphysics`) met en 5.7.0, décidé le 2026-11-28 avec l'utilisateur :
MSVC 14.52, celui de Visual Studio 2026 et des machines Windows de GitHub depuis fin novembre, compile
Jolt 5.6.0 en `/fp:fast` en produits de quaternions faux, et la physique déraille en Release seulement
(les pendules s'envolent, les caisses se posent trop haut). Jolt 5.7.0 corrige ce bug du compilateur ;
le port est celui de la baseline à cette version, à retirer quand la baseline l'aura. Écarté : garder
la 5.6.0 en `CROSS_PLATFORM_DETERMINISTIC` (`/fp:precise`), plus lent et sans les autres corrections.

## Jalons

Chaque jalon se termine par une démo observable dans le projet `samples/sandbox` et des tests.

0. ✅ **Fondations** — `vcpkg.json`, Catch2, `Core` (log, assert, `Result`), dépôt Git.
1. ✅ **Fenêtre** — `Platform` sur SDL3 : fenêtre redimensionnable, événements clavier et
   souris ; `Runtime` : `Application` et boucle à pas fixe ; `Math` sur GLM.
2. ✅ **Vulkan** — instance 1.4, validation, choix du GPU, device, swapchain, couleur de
   fond, redimensionnement en direct.
3. ✅ **Premier maillage** — shaders Slang, buffers VMA, caméra (Y-up, reverse-Z),
   primitives procédurales et import glTF.
4. ✅ **Scène** — entités à UUID, sparse sets, hiérarchie, réflexion, format texte
   commun, lecture et écriture `.dvxscene`, rendu automatique de la scène.
5. ✅ **Outils** — overlay ImGui docking : hiérarchie, inspecteur par réflexion,
   statistiques, console, annulation par commandes.
6. ✅ **Assets et textures** — projet `.dvxproj`, `.dvxmeta`, cache d'artefacts binaires, imports
   en arrière-plan sur un pool de jobs, réimport à chaud, textures BC7/BC5 bindless, matériaux
   (`.dvxmat` et glTF), modèles glTF placés en entités, panneau Assets.
7. ✅ **Rendu PBR** — render graph, forward+ clustered, lumières en unités physiques, ombres en
   cascades, ciel HDR et IBL, exposition automatique, tonemapping AgX, tangentes
   MikkTSpace, énumérations dans la réflexion.
8. ✅ **Éditeur** — mode éditeur du runtime et `devex-editor`, écran d'accueil et projets
   récents, scènes en assets (ouvrir, enregistrer, modifications non enregistrées), viewport
   rendu dans une texture, caméra d'éditeur, sélection sur le GPU et contours, gizmos maison,
   grille et icônes, mode Play sur une copie de la scène avec pause et pas à pas.

9. ✅ **Gameplay en DLL** — moteur en bibliothèque partagée, modules de jeu (composants et
   systèmes), compilation par l'éditeur à chaque modification, rechargement à chaud qui conserve
   les composants, `devex-player`, scène de démarrage, bac à sable devenu projet d'exemple.

10. ✅ **Look de l'éditeur** — thème inspiré de Godot (préréglages, accent, contraste, échelle),
    Noto Sans et JetBrains Mono rendues par FreeType, icônes Lucide colorées, gestionnaire de
    projets, onglets de scènes, barre d'outils du viewport, barre d'état, réglages de l'éditeur,
    barre de titre sombre, interface mélangée en espace d'affichage.

11. ✅ **Physique** — Jolt Physics : corps rigides statiques, cinématiques et dynamiques, colliders
    (primitives, maillages, déclencheurs), corps composés, personnages, couches de collision du
    projet, requêtes, forces et contacts pour le code du jeu, interpolation, formes dans l'éditeur,
    arène jouable dans le bac à sable.

12. ✅ **Préfabs liés** — scènes imbriquées à tous les niveaux, modifications de champs, de noms,
    composants et entités ajoutés, UUID dérivés, instances non résolues conservées, mise à jour
    en direct des instances, marques et Revert dans l'inspecteur, Make Local, Save as Prefab,
    glisser-déposer, instanciation par le code du jeu, préfabs de l'arène.

13. ✅ **Export d'un jeu** — paquet `.dvxpak` (index, compression zstd, mappage mémoire), source
    d'assets abstraite, dépendances suivies depuis les scènes, dossiers toujours inclus, copie du
    moteur et du code du jeu compilé pour le build choisi, icône de l'exécutable, réglages de
    fenêtre du projet, changement de scène pour le code du jeu, fenêtre *Export Game* et
    `devex-editor --export`.

14. ✅ **Gameplay en C#** — .NET hébergé dans le moteur (`hostfxr`, tables de fonctions sans
    marshalling), composants C# devenus des types décrits à l'exécution dont la scène possède les
    données, systèmes `[GameSystem]`, API de base (scène, entités, `Transform`, entrées, temps,
    journal), attributs `[Angle]`, `[Color]`, `[PhysicsLayer]`, `[AssetType]`, `[Hidden]`,
    compilation par le SDK .NET à chaque modification et rechargement à chaud, fichiers de code
    visibles et prévisualisés dans FileSystem avec ouverture dans l'IDE, *Add Component > New
    Script…* en C# ou C++, runtime .NET embarqué dans les jeux exportés, composant `Bobber` et
    système `BobberReport` du bac à sable.

15. ✅ **C# complet** — références d'entités (UUID, suivies dans les préfabs) et listes dans la
    réflexion, l'inspecteur et les fichiers, en C++ comme en C# ; vues C# générées des composants
    du moteur (au build) et du module C++ du jeu (par l'éditeur), vérifiées par empreinte ;
    physique, préfabs, assets, scènes, temps et écran en C# ; `OnCollisionEnter`,
    `OnTriggerEnter`... ; données synchronisées par phase ; état privé conservé au rechargement ;
    erreurs dédoublonnées avec leurs lignes ; fenêtre *C# Debugging* et Play qui attend un
    débogueur ; export qui génère ses vues pour sa build ; cibles, porte et distributeur de
    caisses en C# dans l'arène ; corps en rotation qui ne sont plus reconstruits à chaque pas.

16. ✅ **Audio** — miniaudio et stb_vorbis, import WAV/FLAC/MP3/Ogg Vorbis, clips décodés au
    chargement ou pendant la lecture, `AudioSource` 2D ou spatialisée et `AudioListener` (sinon
    caméra principale), atténuation et Doppler, sources et sons ponctuels en C++ et C#, volumes
    Master et groupes du projet, pause avec Play, aperçu sonore et forme d'onde dans l'inspecteur,
    icônes et distances dans le viewport, clips dans les jeux exportés, sons du lanceur, des cibles
    et de la porte, bourdonnement mobile et ambiance en boucle dans l'arène.

17. ✅ **Animation squelettique** — import des squelettes et des animations glTF en sous-assets du
    modèle, une entité par os, `SkinnedMeshRenderer` et `Animator`, skinning dans le vertex shader
    (couleur, ombres, sélection, picking), fondu croisé entre clips, root motion optionnel vers la
    `Transform` ou le `CharacterController`, API C++ et C#, panneau Animation avec piste temporelle
    et images clés, robot rigué qui patrouille et salue dans l'arène.

18. ✅ **Éditeur de texte** — coloration syntaxique dessinée par-dessus le champ (C++, C#, CMake,
    JSON, `.dvx*`), numéros de ligne et ligne courante, recherche et remplacement, aller à la
    ligne, commentaire par raccourci, indentation automatique, espaces de fin retirés à
    l'enregistrement, autocomplétion des mots-clés et des noms du moteur, et erreurs de
    compilation marquées dans la marge.

19. ✅ **Écrans de l'éditeur** — 2D, 3D et Script au centre de la barre de menus, à la manière de
    Godot : l'écran choisi est seul au centre de la fenêtre, sans onglet, et l'écran Script montre
    la liste des fichiers du projet et le plan du fichier ouvert à côté de l'éditeur de texte.

20. ✅ **Interfaces** — polices cuites en atlas de distances signées, composants `Canvas`,
    `UiRect`, `UiImage`, `UiText`, `UiButton` et `UiLayout`, placement par ancrages et marges puis
    par conteneurs, passe de dessin dédiée après le tonemapping, survol, clic, focus au clavier et
    à la manette, manettes dans `Devex::Platform`, API C++ et C# (`Ui`), écran 2D de l'éditeur pour
    poser les éléments, et menu, réglages, pause et HUD du bac à sable.

21. ✅ **Transparence et post-traitements** — matériaux transparents triés et dessinés après
    l'opaque, prépasse de profondeur, de mouvement et de normales, anticrénelage temporel à la
    place du MSAA, occlusion ambiante en espace écran, bloom, table de couleurs, vignette, grain et
    aberration chromatique, tous réglés sur la caméra.

22. ✅ **Culling et ombres locales** — boîtes englobantes cuites à l'import, tronc de vue sur CPU
    pour la caméra, les cascades d'ombre et chaque vue locale, et ombres des spots et des lumières
    ponctuelles dans un atlas dont les tuiles vont aux lumières les plus importantes.

23. ✅ **Interfaces complètes** — champs de saisie sur une ou plusieurs lignes avec sélection,
    presse-papiers, mot de passe et texte de remplacement, saisie de texte et répétition des
    touches dans `Devex::Platform`, découpe par lot et défilement à la molette, crénage, texte
    riche avec icônes, neuf parts à la taille de la texture, curseurs et cases à cocher, liaison
    de données, thèmes `.dvxtheme` référencés par le canevas, polices étendues au latin d'Europe
    centrale et à la ponctuation courante, et écran de réglages du bac à sable qui montre le tout.

24. ✅ **Fiabilité du lecteur** — journal dans un fichier pour le lecteur, les jeux exportés et
    l'éditeur, rapport de plantage avec pile symbolisée et minidump, symboles des builds Release,
    recompilation du code périmé avant de jouer, et jeux exportés sans fenêtre console, qui
    montrent leur erreur fatale dans une boîte de dialogue.

25. ✅ **Thèmes dans l'éditeur** — thèmes appliqués à la scène éditée hors Play et avant la mise
    en page, valeurs lues une seule fois, champs écrits par un style grisés dans l'inspecteur,
    état du style et ouverture du thème depuis l'inspecteur.

26. ✅ **Intégration continue** — GitHub Actions sur Windows (Visual Studio 2026, SDK Vulkan,
    Ninja, cache des paquets vcpkg), Debug et Release avec le C#, avertissements en erreurs,
    tests sans ceux qui demandent un GPU, erreurs publiées en annotations ; en service sur `main`
    depuis le jalon 39.

27. ✅ **Profileur** — zones nommées sur chaque thread, rassemblées par image, temps GPU de chaque
    passe du render graph par timestamps, zones du jeu en C++ et en C#, mémoire des assets par
    type et pour les plus lourds, et panneau *Profiler* : barres des images, chronologie par
    thread et GPU, tableaux CPU, GPU et mémoire.

28. ✅ **Confort de l'éditeur** — sélection multiple (Ctrl et Maj dans l'arbre, rectangle dans la
    vue lu sur le GPU), clics qui descendent dans les instances de préfab, gizmo et inspecteur sur
    plusieurs entités, copier, couper, coller et dupliquer par le presse-papiers du système avec
    UUID neufs, renommage dans l'arbre, entités masquées dans la vue et gardées par projet,
    matériaux glissés sur les objets.

29. ✅ **Chargement asynchrone** — maillages et textures lus et décodés sur les workers, confiés au
    renderer une fois par frame, copies vers le GPU sans attente dans un budget par frame,
    remplaçants en attendant (rien de dessiné, textures par défaut), rechargement qui garde
    l'ancienne version jusqu'à la nouvelle, scènes chargées en arrière-plan avec progression et
    préchargement en C++ et en C#, état du chargement dans l'éditeur.

30. ✅ **Import FBX** — FBX et OBJ lus par ufbx et convertis au repère du moteur (axes, mètres,
    option d'échelle), mêmes assets qu'un glTF : hiérarchie, maillages à sous-maillages,
    matériaux PBR (cartes de rugosité et de métal assemblées), images intégrées ou voisines,
    squelettes, skinning et animations ; échelle 100 des exports Blender cuite dans la géométrie,
    fichiers voisins copiés avec le modèle, inspecteur des modèles avec leurs réglages d'import.

31. ✅ **Actions d'entrée** — actions bouton, axe et vecteur dans les réglages du projet, liées aux
    touches, boutons de souris, boutons, axes et sticks de manette, zones mortes, contextes
    activables, clavier ignoré pendant la saisie de texte, réaffectation par écoute gardée dans le
    dossier de l'utilisateur, page Input des réglages du projet, API C++ et C#, bac à sable joué
    par actions avec un écran de touches.

32. ✅ **Sauvegardes et réglages du joueur** — sauvegardes d'objets réfléchis en C++ et en C# dans
    des emplacements du dossier du joueur, avec la scène qui joue, restaurée au chargement, et une
    miniature capturée sans l'interface ; version, libellé, date et temps de jeu, sauvegarde
    précédente gardée ; réglages du joueur (volumes, plein écran, synchronisation verticale,
    valeurs du jeu) gardés et appliqués par le moteur ; démonstration dans le bac à sable.

33. ✅ **Tweens et coroutines** — tweens de tout champ numérique, vectoriel, de couleur ou de
    rotation, par code en C++ et en C# ou par le composant `Tweener`, avec délai, boucles,
    aller-retour et séquences ; 22 courbes classiques et courbes dessinées dans l'inspecteur
    (asset `.dvxcurve`) ; coroutines `co_await` en C++ et `async Coroutine` en C#, qui attendent
    le temps, les frames, des conditions, les tweens et les tâches et s'arrêtent avec leur entité
    ou leur composant ; démonstration dans le bac à sable.

34. ✅ **Particules** — émetteurs simulés sur le CPU en parallèle, réglés dans le composant
    `ParticleEmitter` (émission, formes, forces, bruit, courbes sur la vie, collisions avec la
    physique, sous-émetteurs), traînées des particules et composant `TrailRenderer`, rendu en
    billboards, particules étirées, couchées ou dressées et rubans, doux au contact des surfaces,
    éclairés ou non, triés avec les surfaces transparentes ; aperçu dans l'éditeur, API C++ et C#,
    démonstration dans le bac à sable.

35. ✅ **Sprites et caméra 2D** — caméra orthographique, textures découpées en sprites à l'import
    (unique ou grille, pixels par unité, pivot, bords) et filtrées au pixel près, composant
    `SpriteRenderer` (simple, découpé en neuf, répété, retourné, éclairé ou non), couches de tri
    nommées et ordre, animations nommées `.dvxframes` jouées par `SpriteAnimator` ; vue 2D de
    l'éditeur, inspecteurs des textures et des animations ; jeu de plateformes du bac à sable.

36. ✅ **Tuiles** — composant `Tilemap` aux cellules rangées par blocs dans la scène, retournées ou
    non, tilesets `.dvxtileset` (sprite, collision, animation et données par tuile), rendu en lot
    parmi les sprites, peinture dans la vue (pinceau, gomme, rectangle, remplissage, pipette) avec
    un trait par annulation, inspecteur des tilesets, API C++ et C# ; le niveau du jeu de
    plateformes du bac à sable en tuiles.

37. ✅ **Physique 2D** — Box2D 3.1 derrière le module `Physics2D` : corps rigides 2D statiques,
    cinématiques et dynamiques, colliders boîte, cercle, capsule et polygone, déclencheurs,
    collisions à sens unique, collider généré des tuiles, personnage « move and slide » (pentes,
    marches, sol, corniches, plateformes mobiles, poussée), requêtes, forces et contacts en C++ et
    en C#, formes dessinées dans l'éditeur ; le jeu de plateformes du bac à sable simulé.

38. ✅ **Machines à états d'animation** — asset `.dvxanimator` de paramètres, d'états et de
    transitions (conditions, temps de sortie, fondus, « Any State »), arbres de mélange 1D et 2D,
    états qui jouent des animations de sprite, joué par l'`Animator` ; panneau de graphe de nœuds
    avec son annulation, réglages dans l'inspecteur, suivi en direct pendant le jeu ; API C++ et C# ;
    le robot et le chevalier du bac à sable s'en servent.

39. ✅ **Navigation** — Recast & Detour derrière le module `Navigation` : maillage cuit dans
    l'éditeur depuis les colliders statiques (asset `.dvxnavmesh` à côté de la scène, par tuiles
    compressées), agents `NavMeshAgent` en foule avec évitement, obstacles `NavMeshObstacle` qui
    découpent le maillage pendant le jeu, requêtes de chemin, d'échantillonnage et de rayon en C++
    et en C#, maillage, agents et chemins dessinés dans la vue ; le robot et deux drones de l'arène
    marchent par la navigation.

40. ✅ **Début de Devex UI dans l'éditeur** — contrôles de `Devex::Ui` qui manquaient à un
    éditeur : popups, menus et modales, menus contextuels, infobulles, listes déroulantes, barres de
    défilement, double clic, séparateurs, dépliants, listes virtuelles et tableaux, en C++ et en
    C# ; surfaces d'interface du renderer montrées par ImGui ; panneaux de l'éditeur faits
    d'entités, logés dans une fenêtre ImGui ; le gestionnaire de projets porté ; difficulté et
    infobulles dans les réglages du bac à sable.

41. ✅ **FileSystem et Output en Devex UI** — glisser-déposer dans `Devex::Ui` (sources, cibles,
    glissers venus d'ailleurs) en C++ et en C#, et entre ses panneaux et ImGui ; FileSystem en
    arbre virtuel avec ses menus, le clavier, ses fichiers glissés vers la vue et l'inspecteur et
    les entités lâchées sur un dossier qui deviennent des préfabs ; Output dont le texte se choisit
    et se copie ; panneaux à la taille du texte d'ImGui et mélangés comme lui ; fenêtre Create
    Entity et Add Component en palette (composants et préréglages, recherche, catégories, fiche,
    favoris et récents par projet) ; sac du menu de pause du bac à sable.

42. ✅ **Arbre de scène en Devex UI** — liste virtuelle aux guides fins, entités glissées avant,
    dans ou après une autre (ordre des frères annulable), fichiers de FileSystem lâchés dans
    l'arbre, renommage dans la ligne, clavier, menus avec leurs raccourcis, œil, préfab et code au
    bout des lignes ; endroit du dépôt dans une cible en C++ et en C# ; exports explicites de la
    bibliothèque du moteur (`DEVEX_API`), passée sous la limite de Windows.

43. ✅ **Inspecteur en Devex UI** — champs numériques glissés ou tapés (`UiNumberField`, sommes
    comprises) et sélecteur de couleur (`UiColorPicker`) dans `Devex::Ui`, pour les jeux aussi ;
    inspecteur des entités en cartes repliables, vecteurs aux axes colorés, listes déroulantes,
    dépôts d'assets et d'entités, valeurs du préfab, champs grisés par les styles, plusieurs
    entités, un pas d'annulation par édition ; les assets restent en ImGui dans la même fenêtre.

44. ✅ **Inspecteur des assets en Devex UI** — une page par asset (texture, modèle, son, courbe,
    sprite frames, tileset, animator, tout autre asset), par fichier de code et par état ou
    transition de l'Animator, et le peintre de tuiles, sans plus d'ImGui dans l'Inspecteur ;
    réglages d'import appliqués par *Reimport* comme dans Godot ; `UiImage` qui montre un sprite
    et garde ses proportions, `UiPlot` pour les courbes et les ondes, en C++ et en C#.

45. ✅ **Réglages et dialogues en Devex UI** — Editor Settings et Project Settings avec leurs
    sections à gauche et un filtre comme Godot, matrice de collision aux noms penchés, Input Map
    avec sa fenêtre d'événement qui écoute la prochaine touche, fenêtres Export et C# Debugging,
    dialogues New Script, modifications non enregistrées et About ; pièces de formulaire communes
    (`FormUi`) à l'inspecteur et aux fenêtres.

46. ✅ **Statistics et Profiler en Devex UI** — moniteurs à la Godot, une courbe par mesure ;
    Profiler en barres, timeline zoomable et onglets CPU, GPU et Memory ; `UiPlot` avec une
    couleur par valeur, une série derrière, des repères, une valeur éclairée et la valeur sous le
    pointeur, en C++ et en C#.

47. ✅ **Texte mis en cache** — les lettres de chaque texte gardées d'une image à l'autre par
    élément (`ui::TextCache`), replacées seulement quand le texte, son style, sa police ou la
    taille de sa boîte changent ; largeurs mesurées gardées dans l'éditeur.

48. ✅ **Cadre de l'éditeur en Devex UI** — barre de menus, barre d'état, onglets des scènes
    (glisser pour les ranger, croix et bouton du milieu, point des modifications, **+**, molette)
    et barre d'outils de la vue ; menus décrits en données et infobulles dans une couche au-dessus
    de la fenêtre ; même barre pour les outils par-dessus un jeu.

49. ✅ **Animation et Animator en Devex UI** — timeline qui zoome et défile comme celle de Godot,
    graphe des états avec ses nœuds, ses liens et ses menus, paramètres suivis en direct pendant le
    jeu ; `UiLine` (lignes brisées et flèches) et les marques de `UiPlot` dans le moteur, en C++
    et en C#.

50. ✅ **Éditeur de texte en Devex UI** — `UiTextArea` dans le moteur (seules les lignes en vue
    sont placées, annulation qui retient aussi ce que les outils écrivent, Tab et indentation,
    mots, pages, couleurs par morceau) ; écran Script comme celui de Godot : fichiers ouverts à
    gauche, menus File, Edit et Search, recherche, remplacement, aller à la ligne, complétion.
    Editor Settings > Script Editors choisit séparément pour C#, C++ et les fichiers Devex entre
    Devex Script, l'application du système et un exécutable externe ; ses arguments acceptent
    `{file}` et `{project}`, sans passer par un shell. « Open as Text » suit ce choix, tandis que
    « Edit in Devex Script » ouvre toujours l'éditeur intégré. Compilation propose Automatic ou
    Manual : en manuel, les sauvegardes internes et externes restent en attente de Ctrl+B
    (C++ et C#). Le chargement initial construit toujours les modules manquants ou périmés ;
    après une erreur de compilation, la dernière version compilée reste chargée.

51. ✅ **Ménage avant le dock** — dessins par-dessus la vue (sélection, cadre du jeu, poignées et
    ancres des interfaces, indications) en Devex UI sur un panneau transparent ; widgets ImGui
    sans appelant retirés.

52. ✅ **Le dock en Devex UI** — emplacements comme ceux de Godot (deux de chaque côté, un sous
    les écrans), onglets, barres qui partagent la place, onglets glissés d'un emplacement à
    l'autre, disposition gardée avec le projet.

53. ✅ **Modales en Devex UI** — voile et cadre des modales dans l'interface du moteur ; fenêtres
    de réglages en modales comme dans Godot (titre, croix, Échap), une pile où la dernière ouverte
    se montre.

54. ✅ **Entrée et aiguillage hors d'ImGui** — l'éditeur lit le clavier et la souris depuis la
    plateforme et décide qui les reçoit (`EditorHosts`) ; plus de fenêtres ImGui, un compositeur pose
    les images ; glisser entre panneaux, curseur et saisie de texte sans ImGui.
55. ✅ **ImGui ne tourne plus** — couche des outils composée par le renderer avec le pipeline de
    `Devex::Ui` (image de la scène et surfaces lues par des lots) ; mesures du cadre à la Godot ;
    plus de contexte, de backends, de style ni d'atlas d'ImGui.
56. ✅ **Plus d'ImGui** — types des outils en `math::Vec2` et `math::Vec4`, dépendance `imgui` et
    FreeType retirées de `vcpkg.json`.

57. ✅ **CI Linux** — Ubuntu 24.04 et GCC 14, Debug et Release, mêmes tests sans GPU que sous
    Windows ; code relogeable pour la bibliothèque du moteur, tests des processus et des bibliothèques
    sur les deux systèmes.
58. ✅ **Renommer et déplacer dans FileSystem** — F2 en place, glisser sur un dossier, *Move To...*
    avec une liste des dossiers en arbre ; UUID et imports gardés, chemins du projet, onglets et
    textes ouverts qui suivent.
59. ✅ **Moteur installé et téléchargeable** — `cmake --install` écrit un moteur complet et
    déplaçable (programmes, bibliothèques, en-têtes, paquet CMake relogeable) qui compile le code
    C++ des jeux sans les sources du moteur ; la CI le publie pour Windows et Linux ; compilation du
    code C++ des jeux par l'éditeur sous Linux.
60. ✅ **Menus, listes et infobulles hors des panneaux** — les menus ouverts et la liste d'une liste
    déroulante d'un panneau ou d'une fenêtre se placent dans toute la fenêtre de l'éditeur et se
    montrent dans la couche des menus, dans une image à eux ; les infobulles passent par la couche
    au-dessus de l'éditeur.
61. ✅ **Éditeur au repos** — plein régime tant que quelque chose bouge et une demi-seconde après,
    puis une image à chaque événement ou toutes les 250 ms ; *Update Continuously* pour tout
    redessiner, comme dans Godot.
62. ✅ **Traductions** — tables CSV importées, textes des interfaces traduits d'eux-mêmes, `tr()` en
    C++ et `Localization.Tr` en C#, langue du joueur ou du système, polices qui cuisent les
    caractères des traductions ; panneau Translations en tableur, aperçu d'une langue dans la vue et
    réglages Localization du projet.
63. ✅ **Tuiles automatiques** — ensembles de terrains de Godot 4 (coins et côtés, coins ou côtés),
    bits des tuiles peints sur la palette de l'inspecteur, retournements permis par ensemble,
    probabilité des variantes ; pinceau de terrain en Connect ou Path qui accorde les voisines,
    remplissage, pipette et aperçu ; `Tilemaps.SetTerrain` en C#, et les bords, colonnes et
    blocs du sol du bac à sable choisis par le pinceau.
64. ✅ **Éclairage 2D** — `PointLight2D`, `DirectionalLight2D`, `LightOccluder2D` et `CanvasModulate`
    comme dans Godot ; masques de lumière et d'ombre, sprites et tilemaps *unshaded* ; normal maps
    réglées sur la planche ; ombres douces en distances par direction, tuiles qui occultent ;
    gizmos, masques en boutons et réglages dans l'éditeur ; le soir et la torche du bac à sable.
65. ✅ **Articulations** — charnière, glissière, distance (tige, ressort, corde) et fixe, en 3D et en 2D,
    sur une entité à part comme dans Godot ; limites, moteurs, corps reliés qui ne se heurtent pas,
    rupture par force ou couple prévenue en C++ et en C# (`OnJointBreak`) ; gizmos dans la vue ;
    porte, pendule et panneau dans l'arène, porte de pierre dans le jeu de plateformes.
66. ✅ **Shaders des projets** — `.dvxshader` de quatre types (`spatial`, `canvas_item`,
    `particles`, `sky`), structure de Godot et syntaxe Slang, compilés à l'import par le `slangc`
    livré avec l'éditeur ; uniforms renseignés par les matériaux (format 2), erreurs sur leurs
    lignes, rechargement à chaud ; inspecteurs des shaders et des matériaux ; ciel qui éclaire la
    scène ; scène de démonstration et effets du jeu de plateformes.
67. ✅ **Graphes de shaders** — `.dvxshadergraph` des quatre types, changés en code de shader et
    compilés à l'import ; catalogue de l'essentiel de Godot (entrées, constantes, paramètres,
    maths, vecteurs, interpolation, texture, fresnel, bruit, expression) ; erreurs ramenées à
    leurs nœuds ; panneau Shader Graph dans le dock du bas, avec annuler et refaire, et page des
    nœuds dans l'inspecteur ; champ de force dans la scène des shaders.
68. ✅ **Shaders pilotés par le code** — uniforms des matériaux changés pendant le jeu
    (`setShaderParameter`, `Materials.SetShaderParameter`) et rétablis à l'arrêt ; `instance uniform`
    de Godot pour les shaders `spatial` et `canvas_item`, valeurs gardées par les renderers et
    réglées dans l'inspecteur, par le code ou par les tweens ; case *Per Instance* des graphes ;
    cristaux, chevalier qui clignote et rafales de vent dans le bac à sable.
69. ✅ **Événements d'animation** — noms placés à un instant des clips des modèles (dans leurs
    réglages d'import) et sur les images des animations de sprites (dans leur `.dvxframes`), passés
    en boucle, à l'envers et par les machines à états ; `OnAnimationEvent` en C#, liste de l'image
    en C++ et en C# ; ligne *Events* du panneau Animation et champ *Event* des images ; pas du
    robot et du chevalier dans le bac à sable.
70. ✅ **Bureaux Linux** — barre de titre de libdecor sous GNOME Wayland et extensions X11, par un
    port overlay de SDL3 ; éditeur listé parmi les applications du bureau, avec son nom et son icône
    dans le dock ; rapport de plantage sous Linux, appels nommés par `addr2line`.
71. ✅ **Linux vérifié par la CI** — étapes Linux sous `pipefail` (elles n'avaient jamais construit le
    moteur), `libltdl-dev`, moteur empaqueté vérifié entier et avec `slangc` ; tests `[gpu]` sur
    lavapipe sans écran ; export Linux réparé (bibliothèque du moteur, .NET de Linux, module du jeu
    sans chemin de la machine, dossier `export/linux`) et joué dans une Ubuntu vierge ; entrées
    `.desktop` des jeux exportés.
72. ✅ **Isolation du code du jeu** — Play sous une garde (`platform::runGuarded`, signaux sous
    Linux, SEH sous Windows) : un plantage du jeu arrête la partie, rend la scène éditée, recharge le
    module et ouvre *The game crashed* avec *Save All Scenes* ; exceptions des systèmes C++ notées
    comme celles du C#.
73. ✅ **La scène et le jeu côte à côte** — vues du renderer (`RenderWorld::views`, chacune dans sa
    soumission, avec ses contextes, ses descriptor sets et son historique) ; en Play, le centre montre
    la scène par la caméra de l'éditeur, où l'on change la partie en cours, à côté du jeu, avec une
    barre déplaçable, les boutons qui rendent le centre à l'un ou à l'autre et la forme du jeu.
74. ✅ **Couches et masques d'os** — machines à états par couche dans un `.dvxanimator` (format 2),
    en remplacement ou en ajout, poids par l'asset, le code et un paramètre, masques d'os par noms
    avec leurs branches ; retour à la pose de repos des os laissés libres ; onglet *Layers* du
    panneau Animator et masque coché sur l'arbre du squelette ; le robot salue en marchant.
75. ✅ **Sondes de réflexion** — composant `ReflectionProbe` et asset `.dvxprobe` cuit dans
    l'éditeur par six vues radiance du renderer (lumière en nits, faces remises à l'endroit) ;
    préfiltrage GGX au chargement, sondes de la frame les plus petites d'abord, fondu et correction
    de parallaxe par la boîte ; *Bake* et *Bake All* dans l'inspecteur, boîte dans la vue ; la salle
    aux miroirs de l'arène.
76. ✅ **Volumes d'irradiance** — composant `LightProbeVolume` et asset `.dvxirradiance` : sondes en
    grille cuites dans l'éditeur en harmoniques sphériques d'ordre 2, plusieurs rebonds, trois
    sondes par image ; lumière diffuse du volume à la place du ciel, sondes derrière la surface
    moins écoutées, reflets du ciel assombris dans les pièces ; captures rendues par les vues qui
    ne sont plus dessinées ; CI réparée (lavapipe, `/bigobj`) ; volume dans la salle aux miroirs.
77. ✅ **Lettres à leur taille** — texte des interfaces et de l'éditeur dessiné par FreeType à la
    taille exacte où il s'affiche (hinting léger, stylo au quart de pixel, ligne de base sur un
    pixel entier) dans un atlas de pages remplies au fil de l'eau et mises à jour en place
    (`Renderer::updateTexture`) ; police qui garde son fichier ; distances signées gardées pour le
    texte contourné ou agrandi.
78. ✅ **Contrôles façon Godot 4** — barres de défilement en capsules fines qui s'élargissent sous
    le pointeur, défilement doux de la molette et de la piste ; bordures et ombres douces des images
    (menus, dialogues, infobulles, listes déroulantes), anneau de focus des champs ; image de la
    fenêtre entière (`Renderer::requestWindowCapture`, `devex-editor --screenshot`, test *Editor
    pictures*) ; couleurs de l'interface encodées sur les écrans sans sRGB ; API des jeux 23 ;
    ensuite, cases à cocher façon Godot 4 (case d'accent, coche tracée) et dialogues ajustés à leur
    contenu (API 25).
79. ✅ **Fluidité de l'éditeur** — cascades et atlas d'ombres gardés d'une frame à l'autre tant que
    rien de ce qui les dessine ne change (14,3 → 5,5 ms de GPU pour l'éditeur au repos sur l'arène,
    Iris Xe) ; `devex-editor --profile` écrit où passe le temps d'une frame ; API des jeux 24.
80. ✅ **Ciel et atmosphère** — atmosphère physique de Hillaire (Rayleigh, Mie, ozone, diffusion
    multiple) en tables remplies sur le GPU, soleil teinté par l'air, lumière du ciel en cubemaps
    préfiltrées dans la frame, brume du lointain et brouillard de hauteur qui se fond dans l'horizon ;
    composants `Atmosphere` et `Fog` ; tonemapping encodé sur les écrans sans sRGB ; heure du jour
    (T) dans l'arène ; API des jeux 26.
81. ✅ **Objectif et étalonnage** — profondeur de champ physique avec bokeh (ouverture, mise au
    point manuelle ou automatique, focale tirée du champ de vision), flou de mouvement des objets et
    de la caméra (reconstruction de McGuire, part d'obturation), volumes de post-traitement
    (`PostProcessVolume` : boîte ou global, fondu, poids, priorité, réglages surchargés un à un),
    étalonnage (balance des blancs, filtre, contraste, saturation) ; API des jeux 27.
82. ✅ **Ouverture des projets et journal** — les scènes d'un projet attendent que son code soit
    compilé, derrière un dialogue qui suit la compilation (*Open Now* pour ne pas attendre) ; le C#
    n'est plus chargé deux fois ; catégories du journal tirées du dossier de chaque message, niveaux
    par catégorie (`DEVEX_LOG`, `--log-level`), couleurs dans le terminal, messages répétés
    regroupés, sortie des compilateurs repliée dans *Output* ; temps de l'ouverture dans le journal.
83. ✅ **Terrains** — composant `Terrain` et fichier `.dvxterrain` ; dessin par blocs à LOD continu
    autour de la caméra (CDLOD), hauteurs lues dans le vertex shader ; jusqu'à huit couches de
    matériaux, peintes ou posées par des règles de pente et de hauteur, triplanaires sur les pentes ;
    trous ; herbe en brins qui ondule au vent ; collisions Jolt ; pinceaux de l'éditeur (élever,
    abaisser, lisser, aplanir, bruit, peindre, trous, herbe) annulables ; collines autour de l'arène ;
    API des jeux 28.
84. ✅ **Parité du C# et du C++** — le C# atteint ce que le C++ d'un jeu atteint : entités qui ont un
    composant du moteur (`Scene.EntitiesWith`), fenêtre (`Screen` : taille, titre, plein écran,
    état, échelle), sol des terrains (`Terrains`, et `runtime/TerrainQueries.hpp` pour le C++),
    données des assets (`Meshes`, `Curves`, `Textures`, `Sprites`, `Audio.ClipLength`, nom et type),
    gravité des particules, `Physics.RaycastSolid` ; table de parité à tenir à jour ; API des jeux 29.
85. ✅ **Culling sur GPU** — les instances des matériaux standard sont cullées par une passe compute
    dans la caméra, les cascades, les vues des lumières locales et le picking, puis dessinées par
    lots en dessin indirect (40 000 → 48 draw calls sur une scène de 20 000 objets, 16,6 → 2,4 ms
    de CPU par frame sur l'Iris Xe, image identique ; mesures dans `docs/performances.md`) ; buffers écrits par le CPU placés en mémoire vidéo
    quand la carte le permet ; banc de mesure `Renderer stress benchmark`.
86. ✅ **Navigation des terrains** — cuisson des hauteurs et des trous avec les colliders
    statiques, par bandes dans chaque tuile, sans développer un maillage global ; cartes
    sculptées courantes dans l'éditeur ; détail des hauteurs conservé pour les agents, les
    requêtes et le dessin, y compris après le passage d'un obstacle ; robot du sandbox qui
    patrouille sur la colline. Tests des pentes, trous, changements de tuile, positions mondiales,
    hauteurs face à Jolt, obstacles, cartes en haute résolution et cuisson annulable de l'éditeur.
87. ✅ **Occlusion GPU** — pyramide de profondeur courante et prépasse de récupération : les
    instances cachées sont retirées des dessins de la caméra et réapparaissent dans la frame où
    elles redeviennent visibles ; ombres et picking indépendants ; trois compteurs dans
    *Statistics*, tests d'images en mouvement, scène `occlusion.dvxscene` du sandbox et benchmark
    avec ou sans murs, présentation choisie et attentes séparées ; API des jeux 30.
88. ✅ **Maillages animés en compute** — déformation préparée une fois par pose et vue, réutilisée
    entre les passes et sous-maillages ; positions précédentes pour le mouvement, limites de la
    pose courante pour le frustum et l'occlusion GPU ; compteurs dans *Statistics*, comparaisons
    d'images et de picking, foule de 96 robots dans le sandbox, benchmark animé ; API des jeux 31.
89. ✅ **Poses utiles et mémoire du skinning** — boîtes des sommets par os pour borner la pose
    avant le compute ; poses hors caméra et vues d'ombres redessinées laissées de côté, picking
    conservateur ; déformations partagées entre les caméras d'une frame, pages communes protégées
    jusqu'à la dernière soumission, même si l'acquisition de la fenêtre échoue. Allocation avec
    12,5 % de marge, réduction après une foule et retrait des pages inactives ; compteurs des poses
    écartées, réutilisées et de la mémoire dans Statistics. Tests des limites, images de plusieurs
    vues, ombres hors écran, mouvement, picking et baisse de mémoire ; API des jeux 32.

90. ✅ **Niveaux de détail** — génération de maillages compacts à l'import, choix par caméra selon
    l'erreur en pixels avec hystérésis, matériaux et skin conservés, contrôles dans l'inspecteur ;
    fréquence des poses d'animation selon les spectateurs, temps/événements/transitions conservés,
    root motion chaque frame et ticks répartis ; statistiques, tests de données et d'images,
    benchmarks de géométrie et d'animation, scène `lods.dvxscene` ; API des jeux 33.

91. ✅ **Confort de l'éditeur** — sous-sections de l'inspecteur à séparateurs et titres marqués,
    page Viewport avec tailles, épaisseurs, couleurs et visibilité sauvegardées ; picking et
    déplacement cohérents avec la taille choisie, plans vus par la tranche ignorés. Traits lissés
    en pixels et grille coplanaire stable sous TAA, avec tests de captures et d'occlusion ;
    comparaison d'occlusion à exposition fixe pour supprimer la dépendance au temps réel en CI ;
    API des jeux 34.

92. ✅ **Vulkan 1.3** — première étape d'Android : le moteur demande Vulkan 1.3 au lieu de 1.4,
    dont il n'utilisait aucune fonction ; il exige 256 octets de push constants, la limite de la
    1.4 dont dépend la prépasse, et refuse à sa création une pipeline qui en demanderait plus. Le
    BC devient facultatif : un GPU sans BC refuse les textures BC une à une. Tests du choix du
    GPU et suite `[gpu]` sous validation en 1.3.

93. ✅ **Moteur pour Android** — deuxième étape d'Android : preset `android-arm64` avec le NDK,
    lecteur en `libmain.so` appelé par SDL, SDL une seule fois dans le moteur ; sans éditeur,
    tests, C# ni encodeurs de textures. Pile des plantages par l'unwinder du NDK, horloge des
    fichiers et fuseaux horaires adaptés à sa libc++. Job de CI *Android arm64*.

94. ✅ **Plateforme Android** — troisième étape d'Android, essayée dans l'émulateur : APK minimal
    (projet Gradle du lecteur, activité qui étend celle de SDL, libc++ partagée), package projeté
    dans l'APK, fichiers du moteur extraits, journal dans logcat, sauvegardes dans le stockage
    interne ; surface perdue en arrière-plan et recréée au retour ; touche `Back` et réglage
    *Android Quit On Back*, comme dans Godot ; toucher par la souris émulée. Preset
    `android-x86_64` pour l'émulateur.

95. ✅ **Textures ASTC pour Android** — quatrième étape d'Android : formats ASTC 4×4, conversion
    des textures BC à l'export par basisu (UASTC puis ASTC) avec un cache dans `.devex/android`,
    `--platform android` à l'export en ligne de commande, ASTC activé et vérifié par le renderer.
    Test de la conversion (couleurs et normales) ; à voir encore sur un vrai téléphone.

96. ✅ **Decals** — le composant `Decal`, comme celui de Godot : une boîte qui projette couleur,
    normale, ORM et émission le long de son -Y, rangée dans les grappes des lumières et appliquée
    avant l'éclairage ; fondus haut, bas, d'angle et de distance ; gizmo et catalogue de création ;
    tests des grappes, de l'extraction et d'un decal sur un cube ; API des jeux 39.

97. ✅ **Brouillard volumétrique** — `VolumetricFog` et `FogVolume`, comme ceux de Godot : froxels de
    160 × 90 × 64 éclairés par le soleil à travers ses ombres, par les lumières des grappes et par le
    ciel, reprojetés d'une frame à l'autre et intégrés le long de la vue, appliqués aux surfaces et au
    ciel ; volumes en boîte, ellipsoïde ou partout, qui ajoutent ou creusent ; gizmo, catalogue,
    mesure `DEVEX_STRESS_FOG` du banc d'essai (0,21 ms sur une RTX 4060) ; tests de l'extraction et
    d'un brouillard qui cache un cube puis qu'un volume creuse ; API des jeux 40.

123. ✅ **Une partie commune au renderer, avant WebGPU** — plutôt qu'une couche GPU abstraite, qui aurait demandé de réécrire les 12 500 lignes du renderer Vulkan, ce que le renderer prépare sur le CPU sort de Vulkan, par petits morceaux testés un à un, sans rien changer à l'image : environ 2 650 lignes de `VulkanRenderer.cpp` n'y touchent presque pas. Chaque backend écrit ensuite ces données dans ses buffers et enregistre ses passes, WebGPU seulement celles de Compatibility, comme le renderer Compatibility de Godot partage la préparation de la scène. Faits : les structures que lisent les shaders et qui ne sont que des données (`render/GpuTypes.hpp`, celles qui portent des adresses de Vulkan restent dans `vulkan/GpuData.hpp`), la répartition des ombres dans l'atlas (`render/ShadowAtlas`, la correction de l'espace de clip en paramètre, Vulkan pointant Y vers le bas et WebGPU vers le haut), puis dans `render/FramePreparation` les lumières 2D, l'air et le brouillard, l'interface, et le tri et le regroupement des sprites et des tilemaps. Ce que seul le backend sait (où est une texture pour les shaders, l'index d'un matériau, son shader canvas_item) lui est demandé par des fonctions. Puis les matrices de la vue (`prepareView` : le jitter de l'antialiasing, le ciel d'une vue orthographique, la projection avec l'espace de clip en paramètre) : chaque backend range ces valeurs dans sa propre disposition, les shaders WebGPU n'ayant pas de pointeurs, plutôt que de partager `GpuSceneData` et ses adresses. Attendront le renderer WebGPU, pour être partagés sous la forme dont il aura besoin : les instances, qui servent au culling sur le GPU de Vulkan avec ses commandes indirectes, et les terrains.
122. ✅ **Create New Project comme Godot, et le renderer d'un projet** — la création passe dans une fenêtre du système, disposée comme celle de Godot. À la place de ses trois renderers, deux : **Forward+**, avec tous les effets, et **Compatibility**, qui se limite à ce qui tournera partout, le web compris (pas d'occlusion ambiante, de reflets de l'écran ni de brouillard volumétrique). C'est un réglage du projet (`rendering_method`, écrit seulement pour Compatibility), qui s'applique au monde rendu dans l'éditeur comme dans le jeu (`RenderWorld::limitToCompatibility`) : ce qu'on voit est ce que le web montrera. **Version Control Metadata** propose None ou Git, qui écrit un `.gitignore` (`.devex/`, `export/`) et un `.gitattributes` (`* text=auto eol=lf`), comme Godot. **Edit Now** décoché laisse le projet dans la liste.
121. ✅ **Quand l'éditeur plante, il le dit** — il se fermait sans un mot, laissant son rapport dans un dossier que personne ne connaît. Le processus qui plante n'est plus en état d'ouvrir une fenêtre : son tas ou le fil de sa fenêtre peuvent être ce qui a cassé. Une fois le rapport écrit, le gestionnaire de plantage lance donc `devex-editor --crash-message` (`CrashReporting::notifier`), qui lit le journal et montre le message, avec un bouton vers le dossier. Sous Windows, le lancement se fait sur un fil à part avec une limite de temps, pour qu'un verrou laissé tenu n'empêche pas le processus de finir ; sous Linux, avec `posix_spawn` plutôt que `fork`, dont les gestionnaires veulent ces verrous. Personne n'est prévenu sans personne devant : ni la version console dans un terminal, ni `--screenshot` et `--profile`. Un plantage rattrapé par `runGuarded`, comme le code d'un jeu joué dans l'éditeur, a déjà sa fenêtre. Les jeux exportés ne changent pas.
120. ✅ **Les licences avec le moteur et avec les jeux** — la plupart des licences de ce que Devex livre demandent que leur texte accompagne chaque copie, et les paquets ne contenaient que celle de Devex. `cmake/DevexLicenses.cmake` rassemble à la configuration, dans `bin/licenses`, un fichier par composant : ce que vcpkg a construit pour ce système, sauf les tests et ses outils, plus ce qui vient d'ailleurs (polices, icônes, ufbx, Slang, le runtime .NET). Le dossier est au même endroit dans un build et dans un moteur installé, et l'export y lit. Un jeu emporte les licences de ce qu'il contient, sans celles de libcurl et d'OpenSSL, que l'éditeur est seul à utiliser. Le bouton **Licenses** de la fenêtre **About** ouvre le dossier.
119. ✅ **Un avis de nouvelle version, et la 0.10.0** — la liste des projets dit qu'une version plus récente existe, comme Godot à côté de son numéro, et le bouton ouvre sa page GitHub : on lit ce qui change et on télécharge soi-même, rien ne s'installe sans nous. Actif par défaut, une fois par jour au plus, avec **Editor Settings > Network > Check for Updates**. Aucune donnée des projets n'est envoyée, et une absence de réponse ne dit rien. La liste des releases, et pas `releases/latest`, car les 0.x sortent par défaut en préversions, que `latest` ignore ; une version 1.0 ou plus n'entend plus parler des préversions. L'adresse ouverte est construite ici à partir d'un numéro fait de chiffres et de points : rien de ce que dit le réseau ne choisit la page. libcurl, plutôt que l'outil `curl` du système, pour marcher sur une machine qui ne l'a pas : il est lié au programme de l'éditeur seul (`ApplicationConfig::fetchText`), ni au moteur ni aux jeux, et `goesWithExportedGame` écarte `libcurl.dll` des exports. Windows vérifie les certificats ; OpenSSL, lié statiquement sous Linux, lit ceux du système à l'un de ses emplacements connus.
118. ✅ **De vraies fenêtres, et Project Settings et l'export comme Godot** — Project Settings, Editor Settings, l'export et le débogage C# s'ouvrent dans une fenêtre du système, comme chez Godot : un panneau y dessine dans son image d'interface, que le renderer copie dans le swapchain de cette fenêtre, et elle a ses propres appareils d'entrée. Les petits dialogues restent dans l'éditeur pour l'instant, et si le système ou le GPU ne donne pas de seconde fenêtre, le formulaire reste dedans lui aussi. Les réglages reprennent l'arbre et les deux colonnes de Godot, avec Description, Version, Resizable, Borderless, le mode de plein écran et V-Sync Mode ; pas Stretch, Boot Splash ni HDR. L'export a une liste de plateformes, les onglets Options et Resources, les problèmes en rouge en bas et Export All : une configuration par plateforme et pas de préréglages, pour que les projets existants ne changent pas de format.
117. ✅ **Exporter pour l'autre système** — Linux depuis Windows et Windows depuis Linux, avec le moteur de l'autre système livré avec Devex. Détails plus bas.
116. ✅ **Plus de terminal par défaut** — l'éditeur est une application fenêtrée sous Windows, un réglage montre un terminal, et l'export choisit d'en ouvrir un avec le jeu. Détails plus bas.
115. ✅ **De quoi essayer Devex sur d'autres machines** — un rapport système, un modèle de bug, une marche à suivre, et un message clair quand une machine ne peut pas démarrer. Les essais eux-mêmes restent à faire. Détails plus bas.
114. ✅ **Ce que les deux jeux ont montré une fois joués** — le mode sans bords ne cède plus l'écran au pilote, `Input.MouseMode` en C#, et Play lance la Startup Scene quand elle est définie. Détails plus bas.
113. ✅ **Options du joueur** — fenêtré, sans bords ou plein écran, synchro verticale qui s'applique tout de suite et décide alors du rythme, limite de FPS, taille de la fenêtre et compteur, en C#.
     Détails plus bas.
112. ✅ **Deuxième vrai jeu, une aventure 3D** — sur une grille et du CSG, avec une plateforme sur chemin, des ennemis sur navmesh et un personnage animé. Un personnage 3D suit aussi un collider déplacé par le code, et une palette d'une
     seule pièce reste une pièce. Détails plus bas.
111. ✅ **Ce que le premier vrai jeu a montré** — `Time.Scale` pour qu'un jeu se mette en pause, `TryGet` sur les composants C#, un personnage 2D qui suit ce qui bouge sous ses pieds, un bouton caché qui lâche le focus, et un projet jamais
     ouvert qui démarre sur sa scène. Détails plus bas.
110. ✅ **Publication** — un installateur Inno Setup et un zip pour Windows, une archive pour Linux, et une release en brouillon préparée par
     la CI pour un tag `v*`. Décisions plus bas, et [docs/publier-une-version.md](publier-une-version.md).
109. ✅ **Copies de secours** — ce qui n'est pas enregistré est copié dans `.devex/autosave` toutes les 5 minutes et avant Play, et proposé
     après un plantage. Décisions plus bas.
108. ✅ **Compatibilité des projets** — les scènes et tous les fichiers des versions passées s'ouvrent, un projet dit sa version,
     prévient, se copie avant d'être repris, et des fichiers figés gardent la règle. Décisions plus bas et [docs/compatibilite.md](compatibilite.md).
107. ✅ **GridMap** — des pièces posées sur une grille 3D et peintes dans la vue, depuis une scène palette, sans entité par case.
     Dernière étape du level design.
106. ✅ **Blocs CSG** — `CsgBox`, `CsgSphere`, `CsgCylinder`, `CsgPath` et `CsgCombiner`, calculés par Manifold à la volée : un seul
     mesh par solide, avec ses matières, ses collisions et sa navigation. Deuxième étape du level design.
105. ✅ **Chemins** — le composant `Path3D`, une courbe de Bézier dessinée dans la vue 3D, et `PathFollower` qui la suit
     sans code. Première étape du level design, plan ci-dessous.
104. ✅ **Exemple multijoueur et documentation** — la scène `arena_online` du bac à sable : marcher, sauter et lancer des
     balles à plusieurs, avec un menu pour héberger ou rejoindre, et [docs/multiplayer.md](multiplayer.md). Décisions plus bas.
103. ✅ **Plusieurs instances depuis Play** — un menu à côté de Play lance 1 à 4 jeux, chacun son processus,
     côte à côte sur l'écran, connectés entre eux sans code. Pause et Stop agissent sur tous. Décisions plus bas.
102. ✅ **Réplication** — `NetworkSpawner` et `NetworkSync`, sans code : ce qui est instancié sous l'un
     apparaît chez tous, les champs cochés sur l'autre suivent leur autorité, avec le mouvement lissé.
     L'autorité vient de l'hôte, et ceux qui arrivent en cours de partie reçoivent tout. Décisions plus bas.
101. ✅ **Appels à distance** — `[Rpc]` sur une méthode de composant en C#, `game.rpc(...)` en C++, de
     la forme de Godot : `Rpc(nameof(Hit), 25)`, `RpcId(joueur, nameof(Hit), 25)`. Seule l'autorité de
     l'entité appelle par défaut, l'hôte vérifie et ne relaie pas ce qu'il refuse. Décisions plus bas.
100. ✅ **Session multijoueur** — `net::Multiplayer` sur ENet : héberger, rejoindre, quitter, qui est
    là, messages fiables ou non relayés par l'hôte ; en C++ et en C# ; tests à plusieurs joueurs sur la
    boucle locale ; API des jeux 45.

99. ✅ **Export Android dans l'éditeur** — plateforme Android dans la fenêtre d'export et en ligne de
    commande, code C++ compilé avec le NDK pour chaque ABI, APK et AAB par Gradle, clé de débogage ou de
    publication, installation et lancement par `adb`, avertissement pour le C# ; essayé dans l'émulateur
    sur le bac à sable ; API des jeux 44.

98. ✅ **Réflexions de l'écran (SSR)** — tracées dans le shader des surfaces, dans la profondeur de la
    prépasse, puis lues dans l'image de la frame précédente, plus floue pour les surfaces plus rugueuses,
    à la place de ce que les sondes et le ciel reflètent ; verre, terrains, decals et shaders des
    projets compris ; réglages sur `Camera` et volumes de post-traitement ; panneau poli dans
    l'arène du bac à sable ; tests d'un sol miroir, rugueux et en verre, avec et sans TAA, et de
    l'extraction ; mesure `DEVEX_STRESS_SSR` du banc d'essai ; API des jeux 43.

Ensuite, sans ordre figé : à choisir dans les pistes ci-dessous.

## Ce que le premier vrai jeu a montré — 2026-11-05

Troisième point de la liste pour une 1.0 : faire de vrais petits jeux avec la 0.9. Le premier poursuit le 2DProject de l'utilisateur (hors du dépôt, dans
`D:\\Devex Projects`) : une plateforme en deux niveaux, avec menu, sauvegarde, ennemis et sons de packs CC0. Le second sera une aventure 3D.

- **`Time.Scale`** : un jeu ne pouvait pas se mettre en pause, et le menu de pause du bac à sable laissait le monde tourner. Écarté : `Game.Paused`, qui aurait
  arrêté aussi les scripts du menu et demandé de dire lesquels continuent, comme les modes de traitement de Godot. Avec une échelle, tout le code continue
  de tourner avec un delta de 0, l'interface répond, et le ralenti vient avec. Elle revient à 1 quand Play recommence.
- **`Entity.TryGet` sur les composants C#** : il n'existait que pour ceux du moteur, ce qui surprend au premier composant de jeu qu'on cherche.
- **Un bouton caché lâche le focus** : il gardait le focus du clavier, et Entrée le pressait encore sans qu'on le voie. Le robot l'a trouvé en cliquant sur le mauvais bouton
  après une pause.
- **La scène de démarrage d'abord** : un projet jamais ouvert ouvrait la première scène trouvée, souvent un prefab.
- **Un personnage 2D suit ce qui bouge sous ses pieds, quoi qui le bouge.** Il suivait la vitesse d'un corps cinématique, donc ni un collider déplacé par un script ou une
  animation, et il traversait une plateforme à sens unique qui montait, ses pieds passant sous le dessus avant de la suivre. Il retient maintenant le point du sol sous ses
  pieds, et va où ce point est allé, avant le reste du mouvement. Écarté : calculer une vitesse aux colliders déplacés, qui garde le retard d'un pas et le problème du sens unique ; et
  demander un `RigidBody2D` cinématique comme le `AnimatableBody2D` de Godot, qu'on découvre en voyant son personnage glisser. Un mur l'arrête. En l'air, plus rien ne le porte : le
  jeu garde la main sur sa vitesse, et la vitesse de la plateforme n'est pas ajoutée au saut.
- **Le second jeu, une aventure 3D** (`D:\\Devex Projects\\3DProject`) : une grille pour le sol, du CSG pour le château et la tour, une plateforme sur chemin, des ennemis sur une
  navmesh, un personnage animé, des modèles CC0. Tout a tenu du premier coup, y compris la navmesh sur la grille et le CSG et le transport sur la plateforme.
- **Une palette d'une seule pièce** : une entité du haut avec un enfant passait pour ce qui tient les pièces, et le sol disparaissait sans un mot. Elle reste une pièce quand elle a un mesh.
- **Le personnage 3D sur un collider déplacé par le code** : comme en 2D, il va où va le point sous ses pieds. Sur ce qui a une vitesse, Jolt le portait déjà, et on le laisse faire.
- **Le clavier va au canevas du haut qui a de quoi être pressé** : un écran d'options caché, sur son canevas au-dessus, lui prenait le clavier, et le menu dessous ne répondait plus.
- **Plus de terminal par défaut, demandé par l'utilisateur** : le journal est dans l'Output. Sous Windows, le choix d'avoir une console se fait à la construction du programme, alors `devex-editor` devient fenêtré, et en ouvre une si le réglage le demande. Lancé depuis un terminal, il y écrit.
  Un programme fenêtré ne se fait pas attendre par un terminal, qui ne lit pas non plus son code de sortie : `devex-editor-console`, le même programme à la manière de Godot, sert aux scripts. Les programmes console lancés par un programme fenêtré ouvrent chacun une fenêtre, et SDL ne laisse pas les en empêcher sans perdre leur code de sortie :
  l'éditeur partage donc avec eux une console sans fenêtre. Un jeu exporté gardait déjà son journal dans un fichier sans terminal ; **Terminal** dans l'export ne change que l'en-tête de son programme.
- **Sans synchro verticale, mailbox plutôt que FIFO quand immediate n'existe pas** : Wayland interdit de déchirer l'image, et Mesa n'y propose que `mailbox` et `FIFO` (vu avec le rapport système sous WSLg, et `immediate` revient sous X11). Le moteur retombait sur FIFO, et un jeu restait à 60 FPS sur un écran à 60 Hz, quels que soient ses réglages.
- **Exporter pour l'autre système, décidé avec l'utilisateur** : le moteur de l'autre système vient avec Devex, dans `platforms/`, ce qui marche sans réseau et ne coûte qu'environ 10 Mo. Écarté : le télécharger à la demande comme Godot, avec plus de code et sans rien pour une version non publiée. Une archive de la même version extraite au même endroit marche aussi, pour une version compilée à la main.
  Depuis Windows, un jeu pour Linux sort en `.tar.gz`, car un dossier NTFS ne garde pas le droit d'exécution. L'archive est écrite par le moteur, qui marque ce qui est un programme d'après ses premiers octets, puis compressée par le `tar` de Windows, et reste un `.tar` sans lui. Les deux sens existent, et un `.exe` s'écrit désormais octet par octet, icône comprise : l'API de Windows n'existe pas sous Linux.
  Le C++ ne se compile que sur place. Refuser tout projet avec du C++ aurait bloqué les deux vrais jeux, dont le module vient de la création du projet et n'enregistre rien : seul un module qui fait quelque chose bloque l'export. On regarde son corps sans les commentaires, et tout ce qui n'est pas le corps d'origine compte comme du code.
- **Le rapport marche sans moteur de rendu** : `--report` crée une instance Vulkan et une fenêtre cachée, sans rien de plus, parce qu'une machine qui ne peut pas créer de moteur de rendu est la première à en avoir besoin. Dans l'éditeur, il réutilise l'instance en cours : volk ne charge qu'un jeu
  de fonctions à la fois, et une seconde instance casserait le moteur de rendu. Rien ne part tout seul, et les chemins des outils n'y figurent pas, car ils disent souvent qui est l'utilisateur. Écarté : la télémétrie, et un envoi depuis l'éditeur.
- **La revue de ce que le moteur suppose du GPU** n'a rien trouvé de bloquant : les formats sont ceux que Vulkan garantit partout, les fonctions facultatives sont déjà testées avant usage, et 256 octets de push constants sont offerts par les GPU visés. Ce qu'elle ne peut pas dire vient des essais :
  Wayland, et la présentation quand la fenêtre est cachée.
- **Un projet trop profond le dit** : sous Windows, le compilateur s'arrête dès que le dossier de build dépasse environ 165 caractères, et l'Output ne montrait que la première ligne de CMake. Il montre maintenant tout son message, et l'échec nomme la cause avec le remède. Seuls l'avertissement de CMake
  et l'échec de son test du compilateur, ensemble, l'affirment : l'avertissement arrive bien avant l'échec, et seul il ne prouve rien. Le dossier `builds/<uuid>` prend 8 chiffres au lieu de 36, ce qui donne au projet environ 130 caractères au lieu de 100. Écarté : construire hors du projet, dans un dossier court de l'utilisateur, ce qui lèverait presque toute la limite mais change où vivent les builds. À reconsidérer si la limite gêne vraiment.
- **Sans bords ne clignote plus** : c'était bien une fenêtre de la taille de l'écran, mais un pilote Vulkan sous Windows lui donne alors l'écran à elle seule, et revenir au bureau fait clignoter. Le swapchain le refuse désormais avec
  `VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT`, et ne l'autorise qu'en `Fullscreen`. Écarté en premier recours : une fenêtre plus grande que l'écran d'un pixel, le contournement de Godot, qui dessine une ligne pour rien et oblige Windows à tout recomposer. Il reste possible si un pilote passe outre.
- **`Input.MouseMode`, comme Godot** : visible, caché, capturé, et confiné dans la fenêtre avec ou sans curseur. `MouseCaptured` reste, et passe par les mêmes modes.
- **Play lance la Startup Scene quand elle est définie, sinon la scène courante** : tester un jeu, c'est le lancer par son début. Un onglet ouvert sur cette scène compte, avec ce qu'il n'a pas encore enregistré, comme pour la scène courante. Si le fichier n'existe plus, Play le dit et ne lance rien :
  lancer autre chose cacherait l'erreur.
- **Trois façons de montrer un jeu**, `PlayerSettings.WindowMode` : fenêtré, sans bords et plein écran. Ce que le moteur appelait plein écran était déjà sans bords, ce que les anciens fichiers de réglages gardent.
  Le plein écran prend l'écran à la résolution du bureau : changer la résolution du moniteur demanderait une liste de modes, et personne ne le demande aujourd'hui. `Fullscreen` reste, pour ce qui a été écrit avec.
- **Avec la synchro verticale, l'écran décide du rythme** : la limite de FPS n'a alors plus d'effet, et l'écran d'options la grise. Écarté : les combiner, utile pour jouer à 30 sur un écran à 60, mais
  ce que personne n'attend en décochant une case. Sans moteur de rendu, rien n'attend l'écran, et la limite reste.
- **Les réglages montrent ce qui s'applique** : tant que le joueur n'a pas choisi, `VSync` et `MaxFrameRate` disent ce que le projet a décidé, pas une valeur par défaut qui s'en écarte.
- **Un écran Options, en C#** : `PlayerSettings.MaxFrameRate` et `SetWindowSize`, `Screen.FrameRate` et `UsableSize`, et `VSync` qui s'applique tout de suite, plus au lancement suivant. Comme le
  plein écran, ces choix sont gardés avec les réglages du joueur, et l'éditeur n'en tient pas compte pour lui-même. Écarté : un écran d'options fourni par le moteur, car chaque jeu a son style ; celui de
  ces deux jeux tient dans un fichier C# à copier.
- **Un robot joue pour de vrai** : un composant temporaire écrit la position du joueur, et un script envoie les touches à la seule fenêtre du jeu. Il a parcouru les deux
  niveaux sans aide, ce qui prouve qu'ils sont faisables. Il ne dit pas s'ils sont amusants : c'est à l'utilisateur de le dire.

## Copies de secours — décidé le 2026-11-05

Deuxième point de la liste pour une 1.0. Un plantage perdait tout ce qui n'était pas enregistré. Décidé avec l'utilisateur.

- **Des copies, jamais les vrais fichiers.** Écarté : enregistrer à intervalle régulier, qui écrase le fichier par un essai raté et remplit
  l'historique de git. Une scène récupérée s'ouvre modifiée, et seul Ctrl+S écrit son fichier.
- **Toutes les 5 minutes, réglable, et avant chaque Play** : c'est le code du jeu qui risque le plus de tout faire tomber.
- **La présence des copies dit le plantage.** Quitter normalement ou changer de projet les retire. Écarté : un fichier de session à part, à garder
  cohérent avec elles pour le même résultat.
- **Un index dit ce que chaque copie remplace**, écrit après elles et jamais avant : une scène sans fichier ou un texte hors du projet n'ont pas de chemin
  à reproduire dans le dossier. Écarté : un chemin miroir, plus simple, mais qui ne couvre que les fichiers du projet.
- **Scènes, textes et terrains.** Sculpter est ce qui prend le plus de temps à refaire. Un terrain récupéré retourne dans son fichier, parce que rien ne sait
  aujourd'hui le rouvrir modifié sans y toucher.
- **La fenêtre n'a que deux réponses**, et quitter sans répondre garde les copies pour la fois suivante. Ignorer les copies les met de côté dans
  `.devex/backups/discarded-autosave`, jusqu'à la fois suivante, parce qu'un clic trop rapide ne doit pas tout perdre.
- **Une copie qui dit la même chose que son fichier n'est pas proposée**, ce qui évite l'alerte quand on a enregistré juste avant le plantage.
- **Limite connue** : deux éditeurs ouverts sur le même projet partagent le dossier, et le second proposerait les copies du premier. Le cas est rare, et
  y répondre n'abîme aucun fichier.

## Publier une version — décidé le 2026-11-05

Jusqu'ici, le moteur ne se téléchargeait que depuis les artefacts de la CI, qui disparaissent après 30 jours et demandent un compte GitHub. Décidé avec l'utilisateur.

- **Inno Setup et un zip.** Inno Setup est gratuit, installe sans droits administrateur et sait associer les `.dvxproj`. Écarté : le zip seul, sans raccourci ni
  désinstallation, et un MSI avec WiX, plus lourd et attendu surtout en entreprise.
- **Un brouillon à relire**, créé par la CI pour un tag `v*`, une fois toutes les vérifications passées. Écarté : publier automatiquement, car une erreur
  partirait en public tout de suite ; et déposer les fichiers à la main, facile à rater et impossible à refaire à l'identique.
- **Dans la CI existante, pas un fichier de plus** : la release reprend ce que les jobs viennent de construire et de tester, plutôt que de tout reconstruire
  dans un autre workflow, avec le risque de publier autre chose que ce qui a été vérifié.
- **Le script refuse une version incohérente** : le tag, `CMakeLists.txt`, le bac à sable, les formats figés et le journal doivent dire la même.
- **Pas de signature pour l'instant** : un certificat coûte de l'argent chaque année. Les notes expliquent l'avertissement de SmartScreen.
- **Avant la 1.0, une release est marquée préversion** sur GitHub.

## Compatibilité des projets — décidé le 2026-11-05

Premier point de la liste pour une 1.0. Décidé avec l'utilisateur avant tout code. Les formats texte acceptaient déjà les
anciennes versions, sauf les scènes, et rien ne disait quelle version avait écrit un projet.

La promesse, écrite dans [docs/compatibilite.md](compatibilite.md) : **les fichiers et l'API C#**. Tout fichier d'un projet s'ouvre dans
toutes les 1.x, et l'API C# ne fait que grandir, ce qui part attendant la 2.0. L'API C++ peut changer, puisque l'éditeur
recompile le code du jeu. Écarté : promettre aussi le C++, qui figerait les en-têtes des composants.

Les choix :

- **Un projet ancien prévient et se copie.** Écarté : le convertir sans rien dire, car une erreur de migration n'aurait
  laissé aucun moyen de revenir en arrière ; et tout réécrire à l'ouverture, car chaque fichier prend le format actuel de
  lui-même quand il est enregistré, sans bruit dans le gestionnaire de versions du jeu.
- **Un projet plus récent avertit, et Annuler reste le choix par défaut** : Entrée ne confirme pas. Écarté : le refuser, car on doit
  pouvoir récupérer quelque chose d'un projet ouvert par erreur avec un ancien moteur. Il garde sa version en étant
  enregistré, pour que l'avertissement ne disparaisse pas après la première sauvegarde.
- **La copie va dans `.devex/backups/<version>`**, hors du suivi de version, et ne garde que ce qui est fait à la main. Le code
  n'y va pas : les migrations ne le touchent jamais.
- **Les renommages se disent là où est le champ** (`.was`, `[WasNamed]`), plutôt que dans une table à part ou une étape de format :
  c'est le cas le plus courant, il ne demande aucune version, et l'ancien nom se lit à côté du nouveau. `findField` et
  `ComponentRegistry::find` essaient d'abord les noms actuels, pour qu'un nouveau champ puisse reprendre un nom libéré.
- **Les étapes de format n'existent que pour les scènes**, seul format relu en entier par une table générique (`FormatUpgrades`), et
  aucune n'est encore écrite : la table commence vide. Les autres formats gardent leur lecteur des anciennes versions,
  comme avant.
- **Les garde-fous échouent aussi sur un ajout** : une liste qu'on met à jour à la main se serait vite vidée de son sens. Une
  variable (`DEVEX_UPDATE_FORMATS`) la refait, et le diff montre ce qui change à la relecture.
- **Les anciennes versions sont figées dans le dépôt**, un dossier par version, parce que rien d'autre ne prouve qu'un fichier écrit
  il y a un an se relit. La scène de référence a toutes ses valeurs changées : une valeur par défaut ne prouve rien.
- **L'API C# se compare par réflexion** dans un petit programme `tests/managed/ApiProbe`, sans paquet à télécharger.
- **`0.1.0` est la première version figée.** Les projets existants sans `engine` passeront une fois par la fenêtre, ce qui
  fait une copie de plus mais n'en perd aucune. API des jeux 51.

## Le web — plan décidé le 2026-11-14

Avant la 1.0, les jeux Devex tournent dans un navigateur. Les choix :

- **WebGPU**, un second renderer à côté de Vulkan, qui n'existe pas dans un navigateur. Il est proche de Vulkan, a les compute
  shaders (particules, skinning, culling), et Slang écrit déjà du WGSL. Chrome, Edge, Firefox et Safari récents le lancent ; WebGL 2
  marcherait sur plus de vieux navigateurs, mais sans compute shaders, il aurait fallu refaire ou couper une partie du rendu.
- **Les scènes et le C++ d'abord**, comme Godot 4, qui n'exporte pas le C# vers le web. Le C++ du jeu est compilé avec Emscripten à
  l'export, qu'on installe comme le NDK pour Android. Le C# viendra après.
- **Sans threads d'abord** : les threads demandent à l'hébergeur des en-têtes (COOP/COEP) qu'itch.io sait mettre et GitHub Pages non.
  Le jeu tourne sur un seul thread, chez n'importe quel hébergeur ; une case comme *Thread Support* de Godot viendra ensuite.
- **Compatibility** (jalon 122) est ce que le web rend : un projet Forward+ se verra demander de passer en Compatibility.

Ce que le navigateur change aussi : pas d'UDP, donc pas d'ENet (le multijoueur web viendra avec WebSockets ou WebRTC) ; les
sauvegardes dans IndexedDB ; le son par Web Audio (miniaudio) ; les textures BC n'existent que sur les ordinateurs, il faut donc
d'autres formats ou les textures décompressées ; le jeu attend un clic avant de jouer du son ou de prendre la souris.

Les étapes, chacune livrable et testée :

1. ✅ Le moteur se compile en WebAssembly (Emscripten, triplet `wasm32-emscripten` de vcpkg), et ses tests sans GPU tournent dans Node.
   Le préréglage `web` le construit dans Linux avec l'Emscripten d'`EMSDK` (7.0.0), en bibliothèque statique, sans le backend Vulkan
   (`Renderer::create` répond qu'il n'y a pas de rendu jusqu'à WebGPU), sans l'éditeur ni le lecteur, et sans threads : le système de
   tâches y exécute chaque tâche là où elle est donnée. Le renderer passe par une interface, `RenderBackend`, que Vulkan implémente et
   que WebGPU implémentera. Les exceptions C++ y sont celles de WebAssembly (`-fwasm-exceptions`), pour Devex comme pour ses
   bibliothèques, dont le triplet de `cmake/vcpkg-triplets` ajoute aussi `<iterator>`, que la bibliothèque C++ d'Emscripten n'apporte
   plus en passant. Les tests de ce qu'un ordinateur seul fournit (threads, processus, `slangc`, surveillance des dossiers, outils de
   l'éditeur) sont marqués `[noweb]`. Ce que cette étape a trouvé : en WebAssembly, un pointeur fait 32 bits, et la physique 2D y
   rangeait l'entité de 64 bits d'un corps, dont elle perdait la génération ; un corps pointe maintenant vers l'entité de sa fiche.
2. ✅ Le renderer WebGPU rend les sprites, les tilemaps et l'interface : un jeu 2D tourne dans un navigateur.
   `WebGpuRenderer` (`engine/src/render/webgpu`) implémente `RenderBackend` : le fond de l'environnement exposé, les sprites et
   les tuiles par séries d'une même texture, l'exposition automatique mesurée comme Vulkan, le tonemapping, l'interface et les
   captures. Ses shaders importent les calculs que ceux de Vulkan partagent maintenant (`sprite_shape`, `ui_shape`,
   `tonemapping`), et sont gardés dans le programme. Un test dessine la même scène 2D avec les deux renderers et compare les
   images ; un autre décode des blocs BC7 et BC5 au hasard et compare avec basisu. Le lecteur se construit pour le web
   (`devex-player.js`, `.wasm` et `index.html`, qui charge `game.dvxpak` à côté) : le menu du projet 2D s'y joue, avec WebGPU.
   Décidé le 2026-11-14, avant le code :
   - **Dawn**, l'implémentation WebGPU de Chrome, par le port `dawn` de vcpkg : dans le navigateur, son `emdawnwebgpu` ; sur le
     bureau, le même `webgpu.h` au-dessus de Vulkan ou de D3D12. Le backend WebGPU tourne donc aussi dans les tests GPU de Windows,
     avec des images comparées à celles de Vulkan. Dawn sert aux tests et au développement, pas à l'éditeur livré.
   - **Des shaders 2D à part, en Slang compilé en WGSL** par `slangc` au build : WebGPU n'a ni les pointeurs ni les tableaux de
     textures sans limite des shaders Vulkan. Ils lisent leurs données par groupes de liaison, une texture par lot de sprites, et
     partagent avec Vulkan les fonctions de calcul.
   - **Les textures BC**, celles du bureau, que Chrome, Edge, Firefox et Safari lisent sur ordinateur, comme le *For Desktop* de
     Godot. Un navigateur sans BC (un téléphone) les reçoit décodées en RGBA8.
   - **Les sprites, les tilemaps, le texte et l'interface seulement** : les lumières et ombres 2D, les shaders canvas du projet et les
     particules 2D viennent avec l'étape 3.
   - **Une image à la fois** dans le navigateur, comme Godot : la boucle du runtime est découpée en démarrage, une image et fin. Le
     bureau les enchaîne comme avant ; le navigateur appelle une image à chaque rafraîchissement, après avoir donné son GPU, qu'il
     ne donne qu'en rendant la main. JSPI aurait gardé la boucle telle quelle, mais seuls Chrome et Edge l'ont.
3. La 3D de Compatibility : PBR, ombres, particules, skinning.
   Décidé le 2026-11-15, avant le code : **l'essentiel avant la 1.0**, par sous-étapes commitées une à une : 3a les maillages PBR, les
   matériaux, les lumières, le ciel et l'IBL, le skinning ; 3b les ombres ; 3c les particules, les lumières 2D, le brouillard et
   l'air ; 3d le bloom et le TAA. Après la 1.0 : les terrains et l'herbe, les décalques, les effets d'objectif, la table de
   couleurs et les shaders du projet. **Un groupe de liaison par matériau**, avec ses textures, et les maillages dessinés par
   matériau : WebGPU n'a pas le bindless de Vulkan. **Le CPU et le vertex shader** : le CPU écarte ce que la caméra ne voit pas et
   regroupe les instances, le skinning se fait dans le vertex shader, sans fonction optionnelle de WebGPU, comme le Compatibility
   de Godot.
   - 3a ✅ les maillages, rigides ou skinnés, par lots d'un maillage, d'un sous-maillage et d'un matériau (un par un et du plus
     loin pour les transparents), éclairés par le soleil, toutes les lumières locales (sans clusters) et l'environnement, sur le
     ciel. L'environnement est cuit par le même `ibl.slang` que Vulkan (ses sorties passent en écriture seule pour WebGPU), ou
     blanc pour un ciel d'une couleur, comme Vulkan cuit une texture blanche. Le calcul de la lumière d'une surface (BRDF,
     atténuation, carte de normales, environnement) est partagé avec Vulkan dans `surface_shading.slang`, l'empaquetage des
     lumières dans `packLights`. Un test compare à Vulkan une scène de sphères, de boîtes texturée, transparente et skinnée,
     éclairée par un soleil, une lumière ponctuelle, un spot et un ciel texturé.
   - 3b ✅ les ombres, comme Vulkan : les quatre cascades du soleil (`computeShadowCascades`) dans les couches d'une carte de
     2048, celles des lumières locales dans les tuiles d'un atlas de 4096 (`assignShadowViews`), filtrées par 3x3 comparaisons
     bilinéaires, avec le même biais de pente. Les matrices sont celles de Vulkan, Y vers le bas, pour lire les cartes avec les
     mêmes calculs ; elles sont retournées vers le Y de WebGPU pour les dessiner. La profondeur est bornée plutôt que coupée là
     où l'appareil le permet (`depth-clip-control`). Le test de la 3D compare maintenant aussi les ombres.
   - 3c, les lumières 2D ✅ : les sprites de WebGPU sont éclairés par les lumières 2D à travers leurs normal maps, et cachés
     par les occulteurs comme ceux de Vulkan. Le calcul est partagé dans `sprite_shape.slang`, générique sur la source des
     lumières (`ILights2D`) : les pointeurs de Vulkan, les tampons de stockage de WebGPU. Un test compare une lumière
     ponctuelle et une directionnelle, avec leurs ombres, sur un sol et un sprite à normal map.
   - Décidé le 2026-11-15 : **l'air physique après la 1.0** (le ciel de l'atmosphère, le disque du soleil, le voile du lointain,
     dont il faudrait porter les tables précalculées) : c'est le plus gros morceau de 3c pour le moins de jeux. 3c garde le
     brouillard de hauteur et les particules.
   - 3c, le brouillard et les particules ✅ : le brouillard de hauteur voile les maillages, les particules et le ciel comme sous
     Vulkan (`heightFogOpacity` et `henyeyGreenstein` partagés). Les particules, douces ou non, étirées, à plat ou face à la
     caméra, et les traînées se dessinent avec la forme et la couleur partagées dans `particle_shape.slang`, préparées par
     `packParticles` comme pour Vulkan. Les surfaces transparentes, les particules et les sprites passent dans l'ordre de
     Vulkan (calque, ordre, du plus loin), dans une passe qui lit la profondeur sans l'écrire, que les particules douces
     lisent. La scène WebGPU devient un module, `webgpu_scene.slang`, que les maillages, le ciel et les particules importent.
     Le test de la 3D compare maintenant aussi le brouillard, des particules douces, additives et étirées, et une traînée.
   - 3d ✅ le bloom et le TAA. Le bloom de WebGPU suit la chaîne de Vulkan (un seuil qui divise l'image par deux, quatre
     divisions, quatre additions) avec les mêmes filtres, partagés dans `bloom_filter.slang`, génériques sur l'image lue. Le
     TAA reprend le saut de Halton de Vulkan (`temporalJitter`, partagé), l'historique en alternance, la pondération
     (`temporal.slang`) et la remise à zéro sur un changement brusque d'exposition ; WebGPU ne dessine pas le mouvement de
     chaque pixel : il le reconstruit à partir de la profondeur et des matrices de l'image d'avant, ce qui suit la caméra
     mais pas un objet qui bouge, que le voisinage borne. Un test compare une scène antialiasée et voilée de bloom à Vulkan.
     La 3D de Compatibility est faite, hors de ce qui vient après la 1.0.
4. ✅ **Web** dans la liste de l'export, avec **Run in Browser** sur un petit serveur local, et les problèmes en rouge.
   L'export (`prepareWebExport`, `--platform web` en ligne de commande) met la page (titrée au nom du jeu), le lecteur, ses
   licences et `game.dvxpak` dans `export/web`, et `<jeu>-web.zip` à côté, ses entrées stockées telles quelles. Il refuse en
   rouge un projet qui n'est pas en Compatibility, ou dont le C++ fait quelque chose ; le C# est signalé, comme pour
   Android. `WebServer` sert le dossier sur localhost, jamais au-delà, avec `application/wasm` pour le WebAssembly. Le job
   Web de la CI garde le lecteur (`devex-web`), que la release met dans `platforms/web` des deux éditeurs. L'essai dans un
   navigateur a trouvé ce que Dawn laissait passer : la valeur d'effacement de la profondeur d'une passe en lecture seule
   doit être un nombre.
   Décidé le 2026-11-15, avant le code : **un modèle livré**, comme les export templates de Godot : le lecteur web construit
   (`devex-player.js`, `.wasm`, `index.html`) vient avec l'éditeur dans `platforms/web`, construit par la CI et mis dans
   l'installateur ; un jeu de scènes s'exporte sans rien installer, Emscripten ne servira qu'aux jeux en C++ (étape 5).
   **Un dossier et un ZIP** : le dossier avec la page, le lecteur et `game.dvxpak`, et à côté un ZIP prêt pour itch.io, la
   page à sa racine. **Un petit serveur HTTP intégré** pour Run in Browser, comme Godot : il sert le dossier exporté sur
   localhost et ouvre le navigateur par défaut, sans rien à installer.
5. ✅ Le C++ des jeux compilé avec Emscripten.
   Décidé le 2026-11-15, avant le code : **un lecteur reconstruit pour chaque jeu en C++**. Le modèle web livre aussi le
   moteur en bibliothèques statiques (environ 72 Mo, bien moins compressés) ; à l'export, Emscripten compile le C++ du jeu
   et le lie au moteur dans un `devex-player.wasm` propre au jeu, le plus petit et le plus rapide, sans chargement
   dynamique ; le jeu s'enregistre par sa fonction liée au lecteur plutôt que par une bibliothèque chargée. **Emscripten
   installé par l'utilisateur**, comme le NDK pour Android : l'éditeur le trouve par `EMSDK` ou dans les dossiers habituels d'emsdk,
   exige la version avec laquelle le modèle a été construit (7.0.0), et le dit en rouge sinon, avec la commande qui
   l'installe.
6. ✅ Saisie, plein écran, souris capturée, son et sauvegardes dans le navigateur.
   Décidé le 2026-11-15, avant le code : **IndexedDB** pour ce que le joueur garde, ses sauvegardes, ses réglages et ses
   touches : le dossier du jeu est monté sur l'IDBFS d'Emscripten, chargé avant que le jeu ne le lise, puis réécrit après
   chaque changement et quand la page se cache, comme Godot. Chaque jeu a sa base, nommée par son dossier, même quand
   itch.io les sert tous depuis le même domaine. OPFS attendra les threads. **Le jeu démarre tout de suite** : le son
   part au premier clic ou à la première touche, le plein écran et la souris capturée attendent le clic ou la touche
   suivants, comme le font déjà miniaudio et SDL. **Quitter arrête le jeu**, et la page dit « The game has ended » à la
   place du canvas noir.

Ensuite : les threads, le C#, le multijoueur sur le web.

Le multijoueur web, décidé le 2026-11-15, avant le code : **WebSocket**, celui du navigateur, comme le
WebSocketMultiplayerPeer de Godot : tout y arrive dans l'ordre et à coup sûr, les envois non fiables compris ; WebRTC
pourra venir après. **L'hôte écoute ENet et WebSocket ensemble** : `host(port)` ouvre aussi un serveur WebSocket en TCP
sur le même numéro, et les joueurs du bureau et ceux du navigateur jouent dans la même partie sans que le jeu change de
code ; un jeu dans un navigateur ne fait que rejoindre. **Un proxy documenté chiffre** : l'hôte parle ws, et la doc
montre Caddy devant un serveur dédié pour le wss qu'exige une page en https. **Notre propre code** pour le serveur
WebSocket, poignée de main, SHA-1 et trames, sans dépendance ; le navigateur utilise son propre WebSocket.

Les threads sur le web, décidé le 2026-11-15, avant le code : **une case Thread Support** dans le réglage d'export Web,
décochée par défaut, comme Godot. Un second lecteur est construit avec pthreads (préréglage `web-threads`, triplet
`wasm32-emscripten-threads`), avec **son propre kit**, pour que le C++ d'un jeu ait les threads lui aussi. Cochée,
l'export met **les deux lecteurs**, et la page choisit au chargement : celui avec threads quand le navigateur le permet
(`crossOriginIsolated`, que donnent les en-têtes COOP/COEP), celui sur un thread sinon ; le jeu marche ainsi chez
n'importe quel hébergeur. Le serveur de Run in Browser envoie ces en-têtes. Le son reste en ScriptProcessorNode :
l'AudioWorklet de miniaudio demande ASYNCIFY, bien trop lourd.

## Finitions — plan décidé le 2026-11-17

L'utilisateur veut finir ce qui était resté à moitié, ce qui « fait pas pro ». Choisi avec lui, dans cet ordre, un commit
par point : les chemins des outils, les petits restes (traductions PO, CSG figé en maillage), les add-ons en zip,
l'éditeur de scripts (repli du code, curseurs multiples, sélection en colonnes, retour à la ligne, renommage), Android
tactile (multi-touch, commandes à l'écran, qualité mobile), la 3D de Compatibility laissée après la 1.0, le guide du web
et la relecture de toute la doc, puis la 0.11.0. Laissés pour plus tard : le C# sur Android et dans le navigateur.

1. ✅ **Les chemins des outils**. Décidé le 2026-11-17, avant le code : **vide, automatique**. Une page Export dans Editor
   Settings, avec un champ et Browse par outil : SDK Android, NDK, JDK, emsdk. Vide, l'éditeur cherche comme avant, par
   les variables d'environnement puis les dossiers habituels, et montre en grisé ce qu'il trouve ; rempli, le chemin
   passe avant tout, et n'est pas dépassé quand ce n'est pas l'outil : la ligne en dessous le dit en rouge. Les chemins
   vont dans `editor.dvx`, section `[export_tools]`, que l'export en ligne de commande lit aussi. Le module `platform`
   les tient (`ExportTools.hpp`), parce que l'éditeur ne voit pas le runtime ; la fenêtre d'export redemande donc ce
   qui manque pour Android à chaque fois, au lieu de le savoir une fois pour toutes au démarrage.
2. ✅ **Les petits restes**. Décidé le 2026-11-17, avant le code :
   - **les traductions en PO, la clé dans `msgctxt`**, `msgid` portant le texte de la langue source et `msgstr` la
     traduction, comme Poedit et Weblate l'attendent ; sans `msgctxt`, `msgid` est la clé. Le CSV reste la table que le
     panneau Translations édite ; le PO est ce qu'on échange avec les traducteurs : **Export PO** écrit un `.pot` et un
     `.po` par langue dans un dossier, **Import PO** remplit la colonne de la langue du fichier, sans effacer ce que le
     traducteur a laissé vide. Un `.po` posé dans le projet est lu aussi, comme une table d'une langue. Une entrée
     `fuzzy` compte comme manquante, et d'un pluriel seule la première forme est gardée : Devex n'a pas de pluriels.
   - **un maillage Devex pour figer un bloc CSG** : **Bake to Mesh** écrit un `.dvxmesh` à côté de la scène et crée
     une entité qui le dessine à la place du solide, avec un RigidBody statique et un MeshCollider si la racine avait sa
     collision, comme Bake Mesh Instance de Godot ; le solide reste. Le `.dvxmesh` a sa propre disposition (format 1),
     pas celle des caches d'import, qui change : il se lit dans les versions suivantes. Le glTF, écarté, aurait perdu
     les matières du projet.
3. ✅ **Les add-ons en zip** (étape 2 de leur plan). Décidé le 2026-11-17, avant le code : **une version de Devex trop
   ancienne refuse l'add-on**, avec la raison, plutôt que de casser le projet ; **les dépendances sont listées** dans le
   dialogue d'installation, présentes en vert, absentes ou trop anciennes en rouge, et l'installation se fait quand
   même, la carte de l'add-on gardant l'avertissement tant qu'il en manque : il n'y a pas encore de catalogue pour les
   chercher. Le manifeste gagne `engine` (la plus ancienne version de Devex qu'il demande), `category`, `icon` (une
   image du paquet) et `dependencies` (« id version, id », séparés par des virgules). **Install...** et **Update...**
   prennent un `.zip` ou le `addon.dvxaddon` d'un dossier, **Export...** écrit un `.zip` dont le dossier `<id>` est la
   racine, comme on le partage. Le zip se lit par le décodeur deflate de stb_image, déjà dans le moteur, plutôt qu'avec
   une dépendance de plus ; son écriture passe du runtime au module d'import, que l'export web appelle.
4. **L'éditeur de scripts**, en trois commits. Décidé le 2026-11-17, avant le code, comme Godot :
   - ✅ **le renommage et le retour à la ligne** : **F2** (et Rename Symbol... au clic droit) demande au serveur de
     langage `textDocument/rename` ; Devex écrit sa réponse (`changes` ou `documentChanges`) dans chaque fichier,
     ouvre ceux qui ne l'étaient pas, sans les sauvegarder, et le fichier affiché le reçoit comme une seule
     modification qu'on annule. Le retour à la ligne est une case de `UiTextArea` (`wrap`), pas une option du seul
     éditeur : la zone de texte découpe ses lignes en rangées (`TextAreaRow`) à la largeur de sa vue, recoupées quand
     elle change ; le curseur, la sélection, le dessin et la marge passent par les rangées, et une zone qui ne coupe
     rien en a une par ligne, sans rien garder de plus. Devex Script la règle par **Wrap Lines**, une préférence de
     l'éditeur ;
   - ✅ **le repli du code par l'indentation et les accolades** : une ligne se replie quand elle ouvre une accolade qui
     se ferme plus bas (jusqu'à la ligne de celle-ci, qui reste quand elle commence par elle), quand la suivante est
     une accolade seule (le style de C#, qui replie l'accolade fermante aussi), et sinon quand les suivantes sont plus
     indentées ; les accolades des chaînes et des commentaires sont laissées de côté. C'est une case de `UiTextArea`
     (`folding`), comme `wrap` : la zone calcule la fin du bloc de chaque ligne à chaque changement de son texte, et
     ses rangées laissent de côté les lignes repliées, si bien que le curseur, le dessin et le défilement n'ont rien à
     savoir de plus. Les plis suivent les lignes quand le texte change, et s'ouvrent quand le changement touche ce
     qu'ils cachent ; le curseur passe par-dessus, et un saut à l'intérieur (recherche, Go to Line) les ouvre. La
     flèche est à droite des numéros, Alt+F et Edit > Folding font le reste, comme Godot. Les plis ne sont pas gardés
     à la fermeture d'un fichier, à la différence de Godot, qui les met en cache ;
   - ✅ **les curseurs multiples et la sélection en colonnes, avec les raccourcis de Godot** : Alt+clic ajoute un
     curseur (ou retire celui qui est là), Ctrl+D l'occurrence suivante, Maj+Alt+Haut/Bas un curseur au-dessus ou en
     dessous, Alt+glisser une colonne, Échap revient à un seul curseur. La zone de texte garde son premier curseur
     comme avant et les autres à côté (`TextAreaCaret`), pour que tout ce qui ne connaît qu'un curseur (la
     complétion, le serveur de langage, les outils) reste juste. Une touche est jouée à chaque curseur, du dernier au
     premier dans le texte, chacun laissant en place ceux d'avant et décalant ceux d'après ; les changements d'une même
     image forment un groupe, qu'une annulation reprend d'un coup. Copier joint les sélections par des retours à la
     ligne, et coller autant de lignes qu'il y a de curseurs les distribue. `UiInput` gagne Alt (`caretModifier`) et
     Ctrl+D, que l'éditeur et les jeux remplissent.

5. **Android tactile**, en trois commits. Décidé le 2026-11-17, avant le code, comme Godot :
   - **le multi-touch : une liste de doigts, et la souris émulée gardée**. `Input::touches()` (et `Input.Touches` en
     C#) donne les doigts de l'image dans l'ordre où ils ont touché l'écran, en coordonnées de la fenêtre comme la
     souris, avec leur déplacement, appuyés ou levés dans l'image ; un doigt levé reste listé l'image où il l'est.
     Le premier doigt reste le bouton gauche de la souris tant que **Emulate Mouse From Touch** est cochée (par
     défaut), si bien que les jeux et les interfaces faits pour la souris marchent sans rien changer, et **Emulate
     Touch From Mouse** fait de la souris un doigt, pour essayer un jeu tactile sur le bureau. Ce sont deux réglages
     de la fenêtre du projet, que le jeu donne à SDL en démarrant ; l'éditeur garde les siens. Une liste plutôt que
     des événements, parce que l'entrée de Devex se lit à chaque image ;
   - **les commandes à l'écran : des composants d'interface**, `UiTouchButton` et `UiTouchStick`, comme le
     TouchScreenButton de Godot. Le bouton tient son action tant qu'un doigt est dessus, y compris un doigt qui
     glisse jusqu'à lui ; le joystick suit le doigt posé sur lui jusqu'à ce qu'il se lève, et pousse son action
     (un vecteur, y vers le haut, ou un axe) d'autant que le bouton est loin du centre, au-delà d'une zone morte.
     Ils n'appuient pas sur des touches : ils tiennent des actions, que `InputActions` ajoute aux appareils, si
     bien qu'un jeu qui lit ses actions n'a rien à changer pour le tactile. Ils ne s'affichent que sur un écran
     tactile, là où la souris joue un doigt, et dans l'éditeur, sauf si on décoche Touch Screen Only. Le bouton
     prend son image d'un UiImage, comme UiButton ; le joystick dessine son disque et son bouton ;
   - **la qualité mobile : des réglages par plateforme**, comme les surcharges `.mobile` de Godot. Les effets lourds
     se règlent par caméra et par volume, pas dans le projet : la carte **Android** de Project Settings > Rendering
     ne remplace donc pas des valeurs mais dit ce que le jeu coupe sur Android (antialiasing temporel, occlusion
     ambiante, reflets de l'écran, bloom, effets d'objectif, brouillard volumétrique, ombres des lumières locales), et
     s'il y dessine en Compatibility. Le jeu l'applique à chaque image au monde de rendu, comme Compatibility, et
     sur Android seulement : l'éditeur et les autres plateformes gardent leur image. **Mobile Preset** coupe tout.
     Rien ne baisse encore la taille de l'image ou des ombres du soleil : à mesurer sur un vrai téléphone.

6. **La 3D restante du web**, un commit par morceau. Décidé le 2026-11-17, avant le code : tout ce que Compatibility
   dessine sous Vulkan, l'air physique restant après la 1.0 : les effets d'image, les décalcomanies, les terrains et
   l'herbe, puis les shaders du projet, dont le WGSL est **compilé à l'import, pour les projets en Compatibility**,
   gardé dans le cache comme le SPIR-V : Run in Browser et l'export n'ont rien à recompiler, et les projets en
   Forward+ ne paient rien.
   - ✅ **les effets d'image** : la profondeur de champ et le flou de mouvement passent dans `lens_filter.slang`,
     générique sur les images lues (`ILensImages`), que Vulkan (`lens.slang`) et WebGPU (`webgpu_lens.slang`)
     appellent, comme le bloom et le TAA ; la table de couleurs passe dans `tonemapping.slang` (`IColorTable`).
     WebGPU reconstruit le mouvement de chaque pixel à partir de la profondeur et des matrices de l'image d'avant,
     comme son TAA : il suit la caméra, pas un objet qui bouge seul. Ses sept images de chaque étape sont liées à
     chaque passe, celle qu'elle écrit remplacée par une image vide, ce que WebGPU exige. Un test compare à Vulkan
     une caméra qui glisse, mise au point, avec aberration chromatique et table de couleurs ;
   - ✅ **les décalcomanies** : ce qu'une décalcomanie pose sur une surface passe dans `decal_layer.slang`
     (`layDecal`, générique sur ses textures, `IDecalTextures`), que Vulkan appelle pour chaque décalcomanie de la
     grappe du pixel et WebGPU pour chacune de l'image, sans grappes, comme ses lumières. WebGPU n'a pas de textures
     sans liaison fixe : comme le renderer mobile de Godot, il dessine les textures des décalcomanies dans deux
     atlas de 2048 pixels, les couleurs en sRGB (albédo, émission) et les données (normales, ORM), à la taille de
     chacune mais pas plus d'un demi-atlas, toutes réduites ensemble jusqu'à tenir ; il ne les redessine que quand
     les textures changent. L'atlas n'a pas de mips : de loin, une décalcomanie scintille un peu plus que sous
     Vulkan. La boîte d'une décalcomanie se calcule une fois pour les deux (`decalBox`) ;
   - ✅ **les terrains et l'herbe** : la sélection des blocs (CDLOD de Strugar) et des carrés d'herbe passe dans
     `selectTerrain` (`FramePreparation`), et le reste dans `terrain_shading.slang`, générique sur les cartes
     (`ITerrainMaps`) et les couches (`ITerrainLayers`) : les sommets glissants, les poids peints et par règles, le
     triplanaire, le mélange par la luminosité, les brins d'herbe. Vulkan (`terrain.slang`) lit tout parmi ses
     textures sans liaison fixe ; WebGPU (`webgpu_terrain.slang`) lie les cartes de chaque terrain, et dessine les
     textures de ses couches dans trois tableaux de 512 pixels avec leurs mips (couleurs, surfaces, normales), une
     tranche par couche, refaits quand une texture change ; les couches se lisent avec les pentes de leurs
     coordonnées, que WGSL demande dans les branches. Le terrain jette son ombre dans les cascades et l'atlas ; ces
     passes ne lient rien de la scène, dont elles dessinent les cartes. Un test compare à Vulkan des collines à deux
     couches peintes, avec de l'herbe et l'ombre d'une sphère ;
   - ✅ **les shaders spatiaux du projet** : l'import d'un shader ou d'un graphe de shader d'un projet en
     Compatibility génère en plus son code pour WebGPU (`webSpatialTemplate`), que slangc compile en WGSL et que
     l'artefact garde à côté du SPIR-V ; ce que le WGSL ne sait pas faire devient un avertissement « for the web »,
     et ses matériaux restent standard dans le navigateur. Changer de méthode de rendu réimporte les shaders (le
     hash des réglages de l'import en dépend). Le code du joueur est le même : `webgpu_custom.slang` donne aux
     shaders les mêmes fonctions que `custom.slang`, mais WebGPU n'a pas de textures sans liaison fixe, donc un
     matériau lie celles de son shader, **huit au plus**, chacune avec l'échantillonneur que demande sa texture ;
     au-delà, l'import avertit. WGSL ne prend les pentes des coordonnées que hors des branches : `texture()` les
     prend avant de choisir la texture, puis lit avec elles. La lumière passe par `directLuminance`, générique sur
     le modèle d'éclairage (`IWebLight`), pour que `light()` remplace celui de Devex. Les uniformes d'instance sont
     un tampon de l'image ; les ombres ont leur propre groupe, sans la scène qu'elles dessinent. Un test compare à
     Vulkan un cube texturé avec son `light()`, une sphère pliée par `vertex()` et un découpage qui ombre le sol ;
   - ✅ **les shaders 2D, de particules et de ciel**, avec les sprites éclairés en 3D qu'il manquait au web
     (décidé le 2026-11-18 : tout ce que Vulkan dessine en Compatibility, dans un second commit). Chaque sorte a
     son modèle pour WebGPU, qui s'appuie sur `webgpu_canvas.slang` et `webgpu_particles.slang`, les pendants de
     `canvas.slang` et `particles.slang`, que les sprites et les particules standard lisent aussi. `TEXTURE` et
     `NORMAL_TEXTURE` nomment les textures du dessin, après celles du matériau : slangc reçoit
     `DEVEX_CANVAS_ITEM` ou `DEVEX_PARTICLES`, et `webgpu_custom.slang` les lit alors. WebGPU ne lie que 16
     textures par étape : la scène des sprites et des particules laisse de côté les décalcomanies, qu'ils ne lisent
     pas, pour faire place aux huit du matériau. Un shader de ciel lit les données de la scène seules ; il dessine
     le ciel derrière la scène, et le ciel déplié, dont la lumière de l'environnement est cuite comme d'une texture,
     quand le shader, son matériau ou le soleil changent (le soleil deux fois par seconde au plus), comme Vulkan.
     Un ruban reste dessiné par le shader standard, comme sous Vulkan. Le WGSL des shaders du projet commence par
     `diagnostic(off, derivative_uniformity)` : comme en GLSL et en HLSL, une texture peut être lue dans une
     branche que les pixels prennent ou non. Au passage, `TIME` et le vent de l'herbe comptaient des images sur le
     web : ils comptent des secondes, comme sous Vulkan. Deux tests comparent à Vulkan des sprites d'un shader 2D
     (pliés, teintés, avec un uniforme d'instance, éclairés ou non) et un ciel de shader qui éclaire une sphère,
     avec des particules de shader.
7. ✅ **Le guide du web et la relecture de la doc**. `docs/web.md` dit ce qu'il faut (Compatibility, Emscripten pour le
   C++, un navigateur avec WebGPU), comment exporter, essayer avec Run in Browser, choisir Thread Support et mettre en
   ligne sur itch.io ou ailleurs, ce que le navigateur change et ce qui diffère encore du bureau ; il renvoie à caniuse
   pour les navigateurs plutôt que de figer leurs versions. La relecture a mis le web dans le README (direction,
   renderer, construction, CI), le guide de démarrage et la page des versions publiées, et le tactile dans le README et
   l'API C# ; elle a retiré ce qui était annoncé pour plus tard et qui est fait (les add-ons en zip, l'export web).
8. ✅ **La 0.11.0**, préparée le 2026-11-18 une fois commité le travail sur les tests de formats, qu'elle touchait : la
   version dans `CMakeLists.txt` et le bac à sable, sa section du journal (le web, le tactile, Devex Script, l'éditeur),
   et ses formats figés dans `tests/data/formats/0.11.0`, avec le premier `.dvxmesh`, que le test écrit lui-même en
   figeant une version et relit octet pour octet. Le tag, qui fait publier la release en brouillon, reste à l'utilisateur.

## Le web sur téléphone — décidé le 2026-11-18

Essayé par l'utilisateur sur itch.io : sur un ordinateur (Brave), rien à redire ; sur un téléphone Android, l'arène du
bac à sable tournait à quelques images par seconde, le son grésillait, et on ne pouvait que lancer des balles. Choisi
avec lui, avant le code :

- **Le préréglage mobile par défaut** : la carte **Android** devient **Mobile**, et vaut pour Android et pour les
  navigateurs des téléphones et des tablettes (`platform::isMobile()`, d'après l'agent du navigateur). Un projet qui
  ne l'a pas écrite coupe tous les effets lourds sur téléphone ; une carte écrite garde ce qu'elle ne coupe pas, comme
  avant. Le bureau, l'éditeur et les navigateurs des ordinateurs gardent tout.
- **Les pixels de la page dans le navigateur d'un téléphone**, comme le modèle WebGL de Unity, plutôt que tous ceux de
  l'écran (deux ou trois fois plus par côté) ; et des cartes d'ombre moitié moins grandes (cascades en 1024, atlas en
  2048), qui prenaient 128 Mo et beaucoup d'écritures par image. Pas encore pour Android, où ces tailles sont des
  constantes du renderer Vulkan.
- **Le son par paquets de 4096 images** dans le navigateur d'un téléphone (environ 85 ms au lieu de 33) : miniaudio y
  mixe sur le fil principal, entre deux images.
- **Deux joysticks et des boutons dans l'arène** : marcher à gauche, regarder à droite, Run, Jump et Fire, une action
  ajoutée au projet (et à la gâchette droite). Un doigt ne capture plus la souris, et le navigateur dit qu'il a un écran
  tactile dès le chargement (`navigator.maxTouchPoints`), pour que les commandes s'affichent avant le premier doigt.

Vérifié dans le navigateur intégré en téléphone émulé (les commandes, les pixels, les effets coupés) ; la cadence sur un
vrai téléphone reste à mesurer par l'utilisateur.

## Android sans Vulkan 1.3 — décidé le 2026-11-18

L'APK de l'arène refusait de s'installer sur le téléphone de l'utilisateur, le Galaxy A13 5G déjà noté dans *Android* :
son manifeste exigeait Vulkan 1.3, et ce téléphone n'a que Vulkan 1.1, sous un Android 32 bits. Chrome y fait pourtant
tourner le jeu web, par Dawn sur ce même Vulkan 1.1. Choisi avec l'utilisateur, avant le code :

- **WebGPU en secours** plutôt qu'un troisième renderer en OpenGL ES, ou un renderer Vulkan récrit pour la 1.1 : Android
  essaie Vulkan 1.3, et sinon dessine avec le renderer WebGPU du web, par Dawn (`dawn[vulkan]` pour Android dans vcpkg),
  sur la fenêtre native que SDL donne (`NativeWindow::Kind::Android`). La surface suit cette fenêtre, qu'Android retire
  quand l'app passe en arrière-plan et rend, une autre, au retour. Le manifeste ne demande plus que Vulkan 1.1.
  `adb shell setprop debug.devex.renderer webgpu` force WebGPU, pour l'essayer sur un téléphone en Vulkan 1.3.
- **Une version 32 bits du moteur** (`android-arm32`, triplet `arm-neon-android`, `armeabi-v7a`), choisie dans
  l'export comme les autres architectures (`arm32` dans `[export_android]`). Le WebAssembly avait déjà rendu le moteur
  sûr en 32 bits.

Ces téléphones ont l'image de Compatibility, et les shaders du projet n'y ont leur WGSL que si le projet est en
Compatibility, puisqu'il se compile à l'import pour le web.

## Les API graphiques — plan décidé le 2026-11-19

L'APK de l'arène s'installe et tourne sur le Galaxy A13 5G avec WebGPU, mais il rame, plus que la page itch.io sur le
même téléphone. L'utilisateur veut à terme les principales API, comme Godot : Vulkan, Direct3D 12, Metal, OpenGL et
OpenGL ES ; X11 et Wayland, des systèmes de fenêtres et pas des API graphiques, marchent déjà (jalon 70), SDL choisissant
l'un ou l'autre, et Vulkan comme WebGPU dessinant sur les deux. Choisi avec lui, avant le code :

- **Deux renderers, comme Godot** : le complet, aujourd'hui Vulkan, passera sur une couche commune (le *RenderingDevice*
  de Godot) qui parlera Vulkan, puis Direct3D 12, puis Metal ; c'est le « second backend au besoin réel » qu'attendait
  l'extraction d'une RHI (voir *Rendu*). Le léger devient un renderer **OpenGL 3.3, OpenGL ES 3.0 et WebGL2**, le
  *Compatibility* de Godot, sur un contexte que SDL crée (WGL, GLX, EGL, WebGL).
- **OpenGL d'abord** : les vieux téléphones, sans Vulkan ou avec un pilote Vulkan faible, les navigateurs sans WebGPU
  (Firefox sur Android, les vieux Safari) et les vieux ordinateurs. Direct3D 12 et Metal viendront ensuite ; Metal
  demandera un Mac pour le construire et l'essayer.
- **Les shaders traduits de Slang** : ceux du renderer léger, compilés en SPIR-V puis traduits en GLSL 3.30 et GLSL ES
  3.00 par SPIRV-Cross, au build pour ceux du moteur et à l'import pour ceux du projet. Une seule source. Ni WebGL2 ni
  OpenGL ES 3.0 n'ont de compute : ce que WebGPU calcule ainsi (l'exposition, les cartes de l'environnement) y passe par
  des fragments.
- **OpenGL remplace WebGPU** une fois qu'il dessine tout ce que WebGPU dessine : un seul renderer léger, comme Godot. Le
  web passera par WebGL2, que tous les navigateurs ont ; Android par Vulkan 1.3, sinon OpenGL ES, sans Dawn dans l'APK.
  D'ici là, WebGPU reste le renderer du web et le secours d'Android.
- **L'échelle 3D sur téléphone, avant OpenGL** : sur Android, SDL ignore `SDL_WINDOW_HIGH_PIXEL_DENSITY`, et le jeu
  dessinait chaque pixel de l'écran, environ quatre fois plus que la page sur le même téléphone, ce que le renderer
  OpenGL n'aurait pas changé. Comme `rendering/scaling_3d/scale` de Godot, la scène est dessinée en moins de pixels puis
  agrandie, l'interface gardant chaque pixel de l'écran. Un réglage de la carte **Mobile**, à 0,5 dans le préréglage
  mobile. Les sprites du monde, dessinés dans la même image que la 3D, la suivent. Le navigateur d'un téléphone, qui
  dessine déjà aux pixels de la page, ne la réduit pas davantage.

L'APK à 50 % tourne « super fluide » sur le Galaxy A13. Pour le renderer OpenGL, choisi ensuite avec l'utilisateur :

- **Ses propres shaders Slang** : WebGL2 et OpenGL ES 3.0 n'ont ni storage buffers ni compute, que lisent ceux de
  WebGPU. Ils partagent avec eux les calculs (`sprite_shape`, `ui_shape`, `tonemapping`), comme ceux de WebGPU les
  partagent avec Vulkan. Slang les compile en SPIR-V et **SPIRV-Cross**, par vcpkg comme les autres bibliothèques (l'outil
  pour le build, et plus tard la bibliothèque pour l'import des shaders du projet), les traduit en GLSL ES 3.00 et en
  GLSL 3.30. GLSL ES relie les variables entre les étapes par leur nom : le build les renomme d'après leur emplacement.
- **Les données comme Godot** : les instances en attributs de sommets, l'image et les lumières en uniform blocks (au
  plus 32 lumières locales visibles, 8 par objet, comme son Compatibility), les os dans une texture.
- **La 2D et l'interface d'abord**, comme WebGPU : sprites, tilemaps, texte, interface, fond de l'environnement,
  tonemapping et captures, comparés à Vulkan dans les tests ; puis la 3D.
- **Sonder avant de créer la fenêtre** : une fenêtre d'Android ne sert qu'à Vulkan ou qu'à OpenGL ES, et le moteur saura
  si Vulkan 1.3 est là avant de la créer pour l'un ou l'autre.

**Première étape, faite le 2026-11-19** : `engine/src/render/opengl` dessine le fond de l'environnement, les sprites et les
tilemaps, le tonemapping, l'interface et les captures, en OpenGL 3.3 et en OpenGL ES 3.0, quand on le demande
(`RenderApi::OpenGl`, `RendererConfig::openGlEs` pour OpenGL ES sur un ordinateur). Un test compare ses images à celles de
Vulkan, dans les deux versions. Ce qu'elle a demandé :

- **Ses propres pointeurs de fonctions** (`GlApi.hpp`), que SDL trouve dans le contexte, plutôt que les en-têtes OpenGL
  du système : sous Windows, ils amènent `windows.h`. Ses constantes gardent leur préfixe `GL_`, que `TRUE` ou `RGB` ne
  heurtent pas les macros de Windows.
- **Les framebuffers en sRGB**, comme le swapchain de Vulkan : l'interface translucide s'y mélange en lumière, et non en
  couleurs encodées. La fenêtre le demande à sa création (`SDL_GL_FRAMEBUFFER_SRGB_CAPABLE`) ; WebGL2, qui ne le peut
  pas, aura ses couleurs encodées par les shaders.
- **`SV_VulkanVertexID`** dans les shaders : Slang retire de `SV_VertexID` le premier sommet du draw, que GLSL ES n'a pas.
- **Pas de première instance** en OpenGL ES 3.0 : chaque série de sprites redonne où ses attributs commencent.

**La 3D, faite le 2026-11-19** (`GlScene.cpp`, `gl_scene`, `gl_mesh`, `gl_shadow`, `gl_ibl`) : les maillages, avec ou sans
squelette, leurs matériaux, le soleil et ses cascades d'ombre, les lumières locales et leur atlas d'ombres, la lumière de
l'environnement, le brouillard, les surfaces mélangées parmi les sprites et l'exposition mesurée, comparés à Vulkan en
OpenGL 3.3 et en OpenGL ES 3.0 ; les particules, les décals, les terrains, l'herbe, les effets après la lumière et les
shaders du projet viendront ensuite. Ce qu'elle a demandé :

- **La profondeur de Vulkan**, inversée et de 0 à 1, étirée sur celle d'OpenGL, de -1 à 1, par la correction de clip que
  prend `prepareView` : le tampon de profondeur garde les mêmes valeurs. Le frustum de l'élimination se calcule sans elle.
- **Les ombres dessinées avec les matrices de Vulkan**, Y vers le bas, que les shaders relisent telles quelles : OpenGL
  range ses lignes depuis le bas. Une profondeur de 24 bits en OpenGL ES, qui ne filtre pas les flottants.
- **Les lumières par objet** : au plus 32 par image, celles que la caméra voit, les plus proches d'abord, et 8 par objet,
  celles qui atteignent sa boîte, en octets dans ses attributs. Les os dans une texture de flottants, quatre texels chacun.
- **La lumière de l'environnement cuite par des triangles** sur chaque face des cubes, sans compute, avec les calculs
  d'`ibl.slang`. Un système qui ne dessine pas de demi-flottants s'éclaire de cubes blancs teintés par le ciel.
- **L'exposition lue sans attendre** : la grille de luminance passe par un pixel buffer et une fence, lus une image plus tard.
- **Tous les attributs d'un dessin dans une seule structure** : Slang compte les emplacements de chaque paramètre depuis la
  fin du précédent, ce qui dépassait les 16 d'OpenGL.

**Les particules et les terrains, faits le 2026-11-19** (`gl_particle`, `gl_terrain`, `gl_blit`), ce que l'arène du bac à
sable dessine encore, au-delà des maillages : son brouillard volumétrique et ses effets après la lumière sont coupés sur
téléphone par le préréglage mobile. Ce qu'ils ont demandé :

- **Les particules en attributs d'instance**, et chaque segment d'une traînée avec ses deux points, rangés par le CPU dans
  l'ordre de `trailSegments`. Une particule éclairée prend les lumières qui atteignent le centre de son dessin.
- **Une copie de la profondeur** pour les particules qui s'effacent contre les surfaces : OpenGL ne lit pas ce dans quoi il
  dessine. Elle n'est faite que dans une image qui en a.
- **Les blocs et les touffes d'herbe en attributs d'instance** : une touffe est l'instance de tous ses brins, son diviseur
  étant leur nombre. Les sommets se trouvent par leur indice, sans tampon, comme ceux de WebGPU.
- **Les textures des couches dessinées par un triangle** dans les tableaux, niveau par niveau : une copie de framebuffers ne
  lit pas les textures compressées.
- **`SV_VulkanInstanceID`**, comme `SV_VulkanVertexID` : Slang retire de l'autre la première instance du dessin, que
  GLSL ES n'a pas. Les niveaux d'une texture passent par le bloc uniforme, GLSL ES ne sachant pas les demander.

**OpenGL ES en secours d'Android, décidé le 2026-11-19** avec l'utilisateur, une fois l'arène dessinée en OpenGL :

- **OpenGL ES dès maintenant** plutôt que WebGPU jusqu'à la parité : un téléphone sans Vulkan 1.3 dessine en OpenGL ES 3.0,
  sans les décals, les shaders du projet ni les lumières 2D, qu'OpenGL ne dessinait pas encore. WebGPU reste dans l'APK, que
  `adb shell setprop debug.devex.renderer webgpu` choisit ; `opengl` choisit OpenGL ES sur un téléphone en Vulkan 1.3.
  Le manifeste demande OpenGL ES 3.0, et plus Vulkan : un téléphone sans Vulkan installe le jeu.
- **Les jeux d'un vieil ordinateur en OpenGL 3.3** : sans Vulkan 1.3, le lecteur prend OpenGL au lieu de refuser le jeu.
  L'éditeur, dont les outils dessinent avec Vulkan, ne le fait pas.
- **Le choix avant la fenêtre**, comme décidé : `Renderer::chooseApi` crée une instance Vulkan et inspecte les GPU comme le
  renderer, sans surface ; l'application fait la fenêtre pour l'API choisie.

**La suite, décidée le 2026-11-19** une fois l'APK essayé sur le Galaxy A13, où il tourne en OpenGL ES. L'utilisateur veut
OpenGL, OpenGL ES et Vulkan finis pour tous les appareils, puis le C# dans tous les jeux, sur toutes les plateformes :

- **Vulkan 1.3 suffit** : Vulkan reste le renderer complet, là où un GPU a Vulkan 1.3, l'adressage des tampons et les
  textures sans limite. Les autres appareils dessinent avec OpenGL ES ou OpenGL. Écartés : descendre à Vulkan 1.1, qui
  demanderait de réécrire le cœur du renderer Vulkan, et MoltenVK pour Apple, que Devex n'exporte pas encore.
- **Finir OpenGL**, c'est dessiner ce que dessine Compatibility, comme WebGPU : les décals, les lumières 2D, le bloom,
  les effets d'objectif, l'antialiasing temporel et les shaders du projet. Puis WebGL2 dans le navigateur, et WebGPU
  retiré du web et d'Android, comme décidé. Le C# sur toutes les plateformes vient ensuite, avec son propre plan.

**Les décals d'OpenGL, faits le 2026-11-19** : WebGPU lit tous les décals de l'image pour chaque pixel, dans un storage
buffer qu'OpenGL ES 3.0 n'a pas. OpenGL les range comme ses lumières locales et comme le renderer mobile de Godot : au plus
64 par image dans un bloc uniforme, ceux que la caméra voit, les plus proches, et 8 par objet, ceux dont la boîte touche la
sienne, en octets dans ses attributs. Un téléphone ne lit ainsi que les décals d'un objet. Leurs textures sont dans deux
atlas, couleurs et données, comme ceux de WebGPU.

**Les lumières 2D d'OpenGL, faites le 2026-11-19** : le moteur en rassemble au plus 64 par image, dont 16 avec ombres. Elles
tiennent dans un bloc uniforme, et les distances de leurs ombres dans une texture de flottants, une ligne par lumière, lue
texel par texel : OpenGL ES 3.0 n'a pas les storage buffers de WebGPU. Un sprite éclairé prend, comme une particule, les
lumières locales qui atteignent son origine, en octets dans un tampon d'attributs à part.

**Les effets après la lumière d'OpenGL, faits le 2026-11-19** : l'antialiasing temporel, la profondeur de champ, le flou
de mouvement et le bloom, avec les filtres que partagent Vulkan et WebGPU, chacun un triangle sur une image de
demi-flottants. Un système qui ne dessine pas de demi-flottants, dont la scène reste à 8 bits, n'en dessine aucun : le
bloom n'aurait rien au-dessus de 1, et le cercle de confusion ne tiendrait pas dans 8 bits.

**Les shaders du projet pour OpenGL, décidé le 2026-11-19** avec l'utilisateur : **traduits pour tous les projets**, pas
seulement ceux en Compatibility comme le WGSL, car un jeu Forward+ passe aussi à OpenGL ES sur un vieux téléphone et doit
garder ses shaders. L'import fait une compilation de plus par shader : slangc en un seul module SPIR-V, que la
bibliothèque SPIRV-Cross traduit entrée par entrée, sur les ordinateurs où tourne l'éditeur. Comme WebGPU, un matériau lie
au plus huit textures ; OpenGL ES n'ayant pas de storage buffers, les valeurs d'instance d'une image tiennent dans un bloc
uniforme de 1024 valeurs, au-delà desquelles un objet prend les valeurs du matériau.
Fait le 2026-11-19 : OpenGL 3.3 et OpenGL ES 3.0 dessinent les maillages, leurs ombres, les sprites, les particules et le ciel
de ces shaders comme Vulkan, dans les tests de comparaison de WebGPU, désormais partagés.

**WebGPU d'abord dans le navigateur, décidé le 2026-11-19** avec l'utilisateur, ce qui revient sur « OpenGL remplace
WebGPU » pour le web : le jeu démarre en WebGL2, mais sous Windows, ANGLE traduit les gros shaders d'éclairage pour
Direct3D 11, dont le compilateur met trop longtemps ; le GPU du navigateur tombe et Chrome bloque WebGL. WebGPU les compile
sans peine. Le navigateur prend donc WebGPU là où il donne son GPU (Chrome, Edge, Firefox récent, Safari 26), et WebGL2
sinon (Firefox sur Android, vieux Safari), au lieu de refuser le jeu. WebGPU ne sort que d'Android, où OpenGL ES le
remplace. Alléger les shaders de WebGL2 vient ensuite.

Mesuré le 2026-11-28 : ce n'était pas leur poids. Le compilateur de Direct3D (FXC), par lequel passe WebGL2 sous Windows,
plantait sur la façon dont ANGLE traduisait les lectures des ombres des lumières ; écrites autrement, tous les shaders
compilent, le plus long en 4 s (les sprites), les autres en moins d'une seconde. WebGPU reste le premier choix du
navigateur, plus complet et plus rapide ; WebGL2 dessine désormais aussi sous Windows.

**Le C# sur toutes les plateformes, décidé le 2026-11-19** avec l'utilisateur, OpenGL fini. Le C# ne tourne que sur
ordinateur, où le moteur héberge le .NET de Microsoft (CoreCLR) par `hostfxr`, qui n'existe ni sur Android ni dans le
navigateur. Ce qui tranche les *Questions ouvertes* :

- **Mono sur Android, comme Godot** : le runtime Mono des packs Android de .NET (`libmonosgen-2.0.so` et la bibliothèque
  de classes), dans l'APK à côté du moteur, démarré par son API d'hébergement (`monovm_initialize`), les points d'entrée
  `[UnmanagedCallersOnly]` trouvés comme avec `hostfxr`. Il garde la réflexion, dont dépend le code managé du moteur :
  le C# des jeux tourne tel quel. L'APK grossit d'environ 10 à 15 Mo. Écarté : NativeAOT, plus petit et plus rapide à
  démarrer, mais sans réflexion libre, ce qui demanderait de réécrire le code managé avec des générateurs de source, et
  encore expérimental sur Android.
- **Android d'abord, le navigateur ensuite**, avec son propre plan : il y faudra le runtime WebAssembly de .NET à côté du
  nôtre, ou NativeAOT-LLVM, expérimental. Godot 4 n'exporte pas encore le C# vers le web.

**Le C# sur Android, décidé le 2026-11-26** avec l'utilisateur :

- **Les packs Mono de .NET 10** (`Microsoft.NETCore.App.Runtime.Mono.android-arm64`, `-arm` et `-x64`, 10.0.15 avec le
  SDK actuel), que l'export obtient par `dotnet publish` du même projet hôte que sur ordinateur, avec l'identifiant
  `android-*` : le C# des jeux et `Devex.Managed` restent en `net10.0`, compilés une fois, et Mono les JIT sur le
  téléphone. L'AOT de Mono pourra venir ensuite, pour démarrer plus vite.
- **Les assemblies extraites au premier lancement** : rangées dans l'APK, puis copiées une fois dans le stockage interne
  de l'application, et de nouveau quand l'APK change. Mono les lit comme des fichiers, ainsi que sur ordinateur. Écarté :
  les lire dans l'APK par un hook de chargement de Mono, comme .NET pour Android, sans copie, mais avec plus de code et
  plus fragile d'une version de .NET à l'autre.
- **Seule la bibliothèque de .NET est élaguée** (ILLink, `TrimMode=partial`) : le moteur et le jeu restent entiers,
  réflexion comprise. Environ 5 à 8 Mo par architecture au lieu de 20 (1,2 Mo en fait pour le sandbox, et 2 Mo de
  Mono). Écarté : tout garder, plus sûr pour un type de .NET lu par réflexion, mais bien plus lourd.
- **Les vues C# lisent où sont les champs au démarrage** : une vue d'un composant C++ gardait les positions de ses champs
  telles que les rangeait la build où elle avait été générée, celle de MSVC sur ordinateur, quand libc++ range autrement
  (`std::string` de 24 octets au lieu de 32, pointeurs de 4 octets en 32 bits). Chaque vue lit désormais ces positions
  dans la réflexion du moteur qui tourne, au premier usage de son type, et la vérification ne compare plus que la forme
  du composant, noms et types de ses champs. Une seule `Devex.Managed.dll` sert ainsi à Windows, Linux, Android, et plus
  tard au navigateur. Écarté : une `Devex.Managed.dll` par architecture, aux positions calculées par un programme
  compilé avec le NDK, sans coût à l'exécution mais avec bien plus de build, et à refaire pour le web.

## Les références de la documentation — décidé le 2026-11-28

Décidé avec l'utilisateur, pour la 1.0 : deux références générées depuis le code, que des tests comparent au code à
chaque build, comme `csharp-api.txt` ; `DEVEX_UPDATE_DOCS=1` les réécrit après un changement voulu.

- **L'API C#** (`docs/reference/csharp.md`) : `tests/managed/ApiProbe --reference` lit `Devex.Managed.dll` et le fichier
  XML de ses commentaires ; chaque type public avec ses membres, leur signature en C# et leur résumé. Ce que
  `[EditorBrowsable(Never)]` cache (`Devex.Internal`, `Bootstrap`) n'y est pas, ni la plomberie des vues.
- **Les composants** (`docs/reference/components.md`) : `devex-bindgen --components-reference`, rangés comme la fenêtre
  **Add Component**, avec son nom et sa description, et leurs champs comme l'inspecteur les montre, leur genre et leur
  valeur par défaut, lue d'un composant créé par défaut.
- **En anglais**, comme l'éditeur, les commentaires et les descriptions dont elles viennent ; les guides restent en
  français. Écarté : un guide « Écrire un jeu en C# » écrit à la main, pour plus tard.

## Le moteur Android dans les releases — décidé le 2026-11-28

Décidé avec l'utilisateur : une release livre le moteur construit pour Android, comme elle livre le lecteur web, et
comme Godot ses modèles d'export. Exporter un jeu vers Android ne demandait jusque-là que le SDK, le NDK et Java côté
outils, mais aussi le moteur Android construit à côté de l'éditeur, depuis les sources.

- **Les trois architectures** : téléphones (`arm64-v8a`), téléphones en Android 32 bits (`armeabi-v7a`) et émulateur
  d'Android Studio (`x86_64`), dans `platforms/android/<ABI>` de l'éditeur installé, sous Windows comme sous Linux.
  Chacune est un `cmake --install --strip` d'un build Android : le projet Gradle du lecteur (`android/`, avec le lecteur
  et le runtime C++ du NDK), la bibliothèque du moteur (`lib/`, que l'export met à côté et à laquelle le C++ des jeux se
  lie), les en-têtes et le paquet CMake des modules de jeu, et les licences. Sans symboles de débogage.
- **La CI d'un tag** les construit et les emballe ; celle de chaque push ne construit qu'arm64, comme avant.
- Écarté : arm64 et l'émulateur seulement, un peu plus léger, mais le 32 bits serait resté à construire soi-même ; et
  rien dans les releases, avec un guide pour construire le moteur Android.

## La personnalisation comme Godot — plan décidé le 2026-11-29

L'utilisateur, en essayant la 0.13.1 : Devex n'est pas aussi personnalisable que Godot, dans Project Settings comme dans
Editor Settings. Décidé avec lui :

- **Un registre de réglages comme Godot** (`devex/asset/ProjectSettings.hpp`) : chaque réglage du moteur a un chemin
  (`display/window/size/mode`), un genre, une valeur dans un nouveau projet, une bulle d'aide. Ses deux premières parties
  nomment sa page (Display > Window), la troisième sa carte quand il en a quatre. Les pages de l'onglet General sont faites
  à partir du registre : chaque ligne a un bouton qui la ramène à sa valeur par défaut, et un « + » qui lui donne une autre
  valeur sur une plateforme (`pc`, `mobile`, `web`, `windows`, `linux`, `android`), comme les `.mobile` de Godot. Un jeu
  exporté applique celles de sa plateforme en ouvrant son paquet.
- **Les réglages du projet** : un chemin que le moteur ne connaît pas est un réglage du projet, ajouté par la barre en haut
  de l'onglet General (chemin, genre, Add), comme Add de Godot. Le code les lit par leur chemin : `ProjectSettings.GetInt`
  et les autres en C#, `asset::settingInteger` et les autres en C++ (avec `context.assets.source()->project()`).
- **Dans le fichier** : les réglages qui avaient déjà leur section la gardent (`[window]`, `[physics]`…), pour ne pas
  changer les projets existants ; les nouveaux réglages du moteur, ceux du projet et les valeurs par plateforme s'écrivent
  en `[setting path=… value=…]` et `[setting_override path=… feature=… value=…]`, seulement quand ils diffèrent d'un
  nouveau projet. Un réel entier s'écrirait comme un entier : il dit `kind="number"`.
- **L'étirement comme Godot**, pour la 2D et le pixel art : taille de base, mode (désactivé, éléments 2D, image entière),
  proportions et mise à l'échelle entière. Les Canvas d'interface gardent leur propre mode, dans cette taille de base.
- **Des bus audio comme Godot** à la place des 8 groupes : nombre libre, volume, couper et solo, chaîne d'effets, bus de
  sortie. Les groupes existants deviennent les premiers bus, et le code qui règle leur volume marche toujours.
- **La traduction de l'éditeur en dernier**, une fois les pages stables.
- Écarté : ajouter les réglages un par un dans les pages écrites à la main, sans retour à la valeur par défaut ni valeurs par
  plateforme générales ; des effets sur les 8 groupes fixes ; l'étirement réduit à une case « pixel art ».

En chemin, un bug trouvé : Project Settings n'enregistrait ni la description, ni la version, ni la méthode de rendu, ni
les réglages mobiles, ni les langues. La copie que la fenêtre modifie est maintenant recopiée en entier (`copyEdited`).

### L'étirement, tel qu'il est fait (2026-11-30)

- **Les réglages de Godot** : `display/window/stretch/mode` (`disabled`, `canvas_items`, `viewport`), `aspect` (`ignore`,
  `keep`, `keep_width`, `keep_height`, `expand`), `scale` et `scale_mode` (`fractional`, `integer`), avec les mêmes
  valeurs par défaut (désactivé, keep, 1, fractional). La taille de base est Viewport Width × Viewport Height.
- **Un calcul pur** (`runtime/DisplayStretch.hpp`, `computeStretch`) donne, pour la taille de la fenêtre : le rectangle où
  le jeu s'affiche (noir autour), la taille du jeu dans ses propres unités, le facteur, la taille de l'image de la scène.
  En `integer`, le facteur est entier, sauf si la fenêtre est plus petite que la base : le jeu rétrécit plutôt que d'être
  coupé.
- **Le rendu** reçoit `RenderWorld::stretch` (et `RenderView::stretch` pour le jeu que l'éditeur joue) : la scène est
  dessinée à la taille du rectangle (`canvas_items`) ou à la taille de base en pixels entiers (`viewport`), puis le
  tonemapping l'étire sur le rectangle, ses pixels en carrés quand le filtre par défaut des textures est Nearest ou le
  facteur entier. Vulkan, OpenGL et WebGPU font de même.
- **Les caméras de Devex gardent leur hauteur** (taille orthographique, angle vertical), là où la 2D de Godot montre des
  pixels : `keep_width` et `expand` agrandissent donc la taille orthographique quand la fenêtre est plus haute que la
  base, pour montrer plus de jeu en bas et en haut comme Godot. Les perspectives gardent leur angle.
- **L'interface** est mise en page dans les unités du jeu, puis placée et agrandie dans le rectangle ; ses lettres passent
  par leurs distances, nettes à toute taille. En `viewport`, elle est dessinée par-dessus l'image étirée, à la résolution
  de l'écran, plus nette que dans Godot qui la dessine dans l'image de base.
- **Le code** : en C#, `Input.MousePosition`, la position des doigts et `Window.Size` sont donnés dans les unités du jeu
  quand il s'étire, comme Godot donne ceux de son viewport ; le mouvement de la souris reste en pixels, pour regarder
  autour de soi. En C++, `SystemContext::display` donne la même chose (nul dans l'éditeur).
- Écarté : changer les caméras en pixels comme la 2D de Godot (tous les projets existants changeraient) ; dessiner
  l'interface dans l'image de base en `viewport`.

### L'écran de démarrage (2026-11-30)

- **Les réglages de Godot** sous `application/boot_splash/` : `show_image`, `image`, `bg_color` (gris 0,14 par défaut),
  `fullsize` et `minimum_display_time` en millisecondes. `use_filter` n'est pas repris : l'image est une texture du
  projet, dont l'import dit déjà le filtre.
- **Sans image, la couleur seule** : Devex n'impose pas son logo aux jeux, là où Godot montre le sien.
- Le jeu (et le Play dans un processus séparé) dessine l'écran avant tout le reste, puis le garde jusqu'au temps minimum
  en répondant à la fenêtre, comme Godot qui attend avant sa première image ; l'image va dans l'export. Le web garde la
  page de chargement du navigateur.

### Les bus audio, tels qu'ils sont faits (2026-11-30)

- **Les groupes deviennent les bus, par leur numéro** : `AudioSettings::buses` remplace les 8 groupes fixes, jusqu'à 32
  bus. Un `AudioSource` garde son bus par son numéro, comme il gardait son groupe : retirer un bus du milieu le laisse
  inutilisé (sans nom) plutôt que de décaler les autres. Le fichier garde `[audio_group index=… name=… volume=…]`, avec
  `mute`, `solo`, `bypass` et `send` quand ils servent, et `[audio_effect group=… kind=…]` dans l'ordre de la chaîne
  (`group=-1` pour Master) : les projets plus anciens se lisent tels quels.
- **Comme le mixeur de Godot** : chaque bus a son volume, couper, solo, contourner les effets, et envoie vers Master ou un
  bus avant lui (jamais après, ce qui empêche les boucles, comme Godot). Master a ses effets, son volume reste Master
  Volume. Les effets reprennent les noms et valeurs de Godot : Amplify, les filtres (passe-bas, passe-haut, passe-bande,
  coupe-bande, plateaux), EQ à 6 bandes, Delay, Reverb (Freeverb), Compressor, Limiter, Distortion et Panner.
- **Dans miniaudio** : chaque bus est un groupe de sons suivi de nœuds d'effets écrits dans Devex (`audio/Effects.cpp`),
  dont les valeurs changent pendant que le son joue ; un nœud n'est refait que si son genre change, pour que les traînes
  continuent.
- **Le code** : `Audio.SetGroupVolume` marche toujours ; `Audio.SetBusMuted`, `IsBusMuted`, `SetBusEffectEnabled` et
  `IsBusEffectEnabled` s'y ajoutent, comme `AudioServer` de Godot.
- **L'éditeur** : la page Audio de Project Settings montre Master puis une carte par bus. Écarté pour l'instant : un
  panneau de mixeur en bas avec des vumètres, comme celui de Godot ; Chorus, Phaser, Pitch Shift, Spectrum Analyzer et
  Record.

### Les réglages de l'éditeur (2026-12-01)

- **Les raccourcis** (`tools/Shortcuts.hpp`) : chaque action de l'éditeur a un identifiant (`scene/save`), une catégorie
  et ses touches, jusqu'à deux, comme Godot ; Editor Settings > Shortcuts les change d'un clic puis des touches, les remet
  ou les retire, et seules celles changées s'écrivent dans `editor.dvx` (`[shortcut id=… keys=…]`). Une lettre suit la
  disposition du clavier, comme avant. Les menus montrent les touches choisies. Annuler et Rétablir restent Ctrl+Z et
  Ctrl+Y : les champs de texte et chaque panneau les prennent aussi.
- **La navigation 3D** (Editor Settings > Viewport > Navigation) : sensibilités de l'orbite et du vol, vitesse de départ
  du vol, du zoom et du déplacement, axes inversés, comme Editors > 3D de Godot.
- **L'éditeur de texte** (Script Editors > Devex Script) : largeur d'une tabulation, numéros de ligne, repli, indentation
  automatique, ligne du curseur.
- **Play** (Compilation > Play) : où va la fenêtre du jeu lancé dans son processus (par défaut, en haut à gauche, au
  centre, à une position, agrandie), comme Run > Window Placement de Godot, et enregistrer les scènes avant de jouer
  (celles qui ont un fichier).

### La langue de l'éditeur (2026-12-01)

- **Comme Editor Language de Godot** : Display > Editor Language, Auto par défaut, qui suit la langue du système ;
  English ou Français. Elle s'applique au démarrage de l'éditeur, comme dans Godot, pour que les panneaux soient
  mesurés une fois dans leur langue.
- **Traduire sans toucher aux appels** : le code garde ses textes en anglais ; la table `tools/EditorTranslations.cpp`
  donne leur français, et les listes de dessin des panneaux affichent la traduction de chaque texte qui en a une, avec la
  `Localization` des jeux (`DrawContext::localization`), les mesures des panneaux de même. Un texte sans traduction
  reste en anglais. Les noms des entités et des fichiers ne sont jamais traduits.
- **Ce qui est traduit** : d'abord les menus, les réglages, le mixeur, les raccourcis, les dialogues et l'export, environ
  730 textes, puis tout le reste (voir *Le français de tout l'éditeur*).
- Écarté : un fichier de traduction à côté de l'éditeur, qui pourrait manquer à une installation ; passer chaque texte
  par une fonction de traduction à chaque appel, des milliers d'endroits.

### La couleur de fond et l'anticrénelage du projet (2026-12-08)

Décidé avec l'utilisateur, comme Godot :

- **La couleur de fond** (`rendering/environment/defaults/default_clear_color`, gris 0,3) : dans une scène sans
  Environment ni Atmosphere, elle se montre telle quelle là où rien n'est dessiné, hors exposition et tonemapping, et
  n'éclaire rien (le ciel par défaut devient noir). L'alpha de l'image de la scène dit ce qu'elle couvre : le ciel écrit
  0, les surfaces opaques 1, les surfaces mélangées s'y ajoutent ; le TAA et les passes de l'objectif le gardent, et le
  tonemapping pose la couleur à travers lui, dans les trois moteurs de rendu. Une scène 3D sans Environment est donc
  désormais éclairée par ses seules lumières, comme dans Godot.
- **L'anticrénelage** (`rendering/anti_aliasing/quality/screen_space_aa` : Désactivé ou FXAA, et `use_taa`) : le FXAA
  de Timothy Lottes est fait dans le tonemapping, sur la lumière de la scène avant les opérateurs, sans passe de plus ;
  il laisse le pixel art agrandi en carrés tel quel. Les caméras gagnent « Project », leur nouvelle valeur par défaut,
  qui suit `use_taa` ; Devex le laisse activé par défaut, là où Godot le coupe, pour que les scènes existantes gardent
  leur TAA. Une caméra qui a choisi Aucun ou Temporel garde son choix.
- Écarté : le MSAA de Godot (des images multi-échantillonnées dans tout le Forward+) ; une couleur de fond qui passe par
  l'exposition et éclaire la scène.

### Le français de tout l'éditeur (2026-12-16)

- **Tout ce que l'éditeur dit** : les bulles d'aide des réglages, les champs des composants, leurs groupes et leurs choix,
  le catalogue de création, les inspecteurs et les panneaux, environ 2 650 textes dans trois tables
  (`EditorTranslations.cpp`, `EditorTranslationsComponents.cpp`, `EditorTranslationsPanels.cpp`). Des tests échouent
  quand un réglage, un champ d'un composant ou une entrée du catalogue n'a pas de français : en ajouter un, c'est ajouter
  sa ligne. Les autres textes ne sont pas vérifiés. Restent en anglais : le journal de la Sortie, les messages d'erreur
  du moteur et les noms des zones du profileur, qui sont ceux du code.
- **Ce que le jeu nomme reste tel quel** : les champs, les groupes et les choix des composants du jeu, les actions, les
  états et les paramètres des animateurs, les uniforms, les calques, les bus, les ressources. Sans cela, une action
  *Fire* ou un champ `Speed` s'afficherait traduit. Un panneau le dit avec `asWritten`.
- **Les composants gardent le nom de leur type** en tête de leur section (`PointLight`), comme les classes de Godot : c'est
  celui du code et des fichiers. La fenêtre de création, elle, montre « Lumière ponctuelle » et le type dessous.
- **Les phrases à trous** passent par `editorFormat`, un `std::format` dont la traduction garde les mêmes trous dans le
  même ordre, ce qu'un test vérifie.
- **Les touches** ont leurs noms à elles (`editorKeys`) : la touche *Delete* est *Suppr*, le bouton *Delete* est
  *Supprimer*.
- **Les filtres** des réglages, de l'inspecteur, des contrôles et de la création trouvent un texte par ses mots anglais ou
  français, sans accents ni majuscules : « echelle » trouve *Échelle*, et `scale` aussi.
- **Les notes** prennent la hauteur de ce qu'elles disent, au lieu d'un nombre de lignes fixé pour l'anglais. La colonne
  des noms de l'inspecteur est plus large hors de l'anglais, et la bulle d'un champ donne son nom entier.

## Améliorer le moteur, en 3D et en 2D — plan décidé le 2026-12-16

Demandé par l'utilisateur : « améliorer considérablement le moteur, surtout pour la 3D et 2D aussi ». Huit projets, choisis
avec lui, faits l'un après l'autre en alternant la 3D et la 2D, chacun testé et enregistré à part :

1. **Les matériaux complets** (fait, ci-dessous).
2. **Les bases 2D** (fait, ci-dessous) : caméra qui suit, ses limites et ses secousses, parallaxe, tri en Y, lignes et
   polygones texturés, modes de mélange des sprites.
3. **L'animation complète** (fait, ci-dessous) : un AnimationPlayer dont les clés touchent n'importe quel champ, les morph
   targets de glTF et FBX, la cinématique inverse.
4. **Aseprite et les sprites** (fait, ci-dessous) : import des `.aseprite`, éditeur de découpage libre.
5. **La lumière en temps réel** (fait, ci-dessous) : lumière indirecte dans l'esprit du SDFGI, ombres plus douces au loin de ce
   qui les porte, ombres des surfaces transparentes.
6. **Les tuiles avancées** (fait, ci-dessous) : isométriques, hexagonales, tournées, tampons, calques, préfabriqués.
7. **Les performances et les grands mondes** : mise à l'échelle temporelle, particules sur le GPU, niveaux chargés par zones.
8. **Les lumières et la navigation 2D**.

### Les matériaux complets (2026-12-16)

La surface standard sait désormais ce que sait le StandardMaterial3D de Godot, dans les trois moteurs de rendu.

- **Ce qu'elle gagne** : textures répétées et déplacées, projection triplanaire (de l'objet ou du monde), couleurs des sommets,
  spéculaire, vernis, anisotropie, liseré, relief en parallaxe, lumière sous la peau, lumière au travers, réfraction, seconde
  série de textures sous un masque, sans éclairage, sans ombres reçues, fondus selon la proximité et la distance.
- **Rien à payer sans détails** : un matériau qui n'en a pas garde le pipeline d'avant. Les autres en ont un second, qui lit un
  masque de ce qu'ils font (`MaterialDesc::features`). Écarté : un pipeline par combinaison, comme Godot, dont les
  compilations font attendre à la première image.
- **Une seule table** (`surfaceProperties()` dans `SurfaceDetails.cpp`) donne à chaque réglage sa clé, son nom, son groupe et sa
  bulle d'aide : le fichier, l'artefact, l'inspecteur et les tests la lisent. Un seul module Slang (`surface_details.slang`) les
  calcule, générique sur la lecture des textures, pour Vulkan, OpenGL et WebGPU.
- **Le fichier** ne passe au format 3 que s'il a des détails : les versions d'avant lisent toujours les autres.
- **La réfraction** copie l'image avant les surfaces mélangées, de plus en plus floue à chaque niveau, et seulement quand un
  matériau visible la lit. Le décalage suit la distance de ce qui est derrière, quatre mètres au plus, pour que le bord de
  l'eau reste où elle touche le sol. Deux surfaces qui réfractent ne se voient pas l'une au travers de l'autre, comme dans
  Godot.
- **Seize textures** : c'est tout ce qu'un shader lit sur certains appareils (OpenGL ES 3.0, WebGL2, un WebGPU au minimum). Une
  seconde version s'y tient : sans décals, sans les textures d'anisotropie, de peau et de transparence (leurs réglages restent),
  sans fondu de proximité, et une réfraction qui suppose ce qui est derrière à un mètre. Sous WebGPU, l'ombre d'une surface
  découpée ignore l'opacité des couleurs de ses sommets.
- **Les imports** : glTF donne ses couleurs de sommets, son second jeu de coordonnées et les extensions `clearcoat`, `specular`,
  `ior`, `anisotropy`, `sheen` (en liseré), `transmission` et `volume` (en réfraction), `diffuse_transmission`, `unlit` et
  `texture_transform` (celle de la couleur pour toutes, sans sa rotation). FBX et OBJ donnent les leurs d'après les matériaux
  d'Autodesk, d'Arnold, de 3ds Max et les `.mtl` physiques. Un maillage coloré sans matériau en reçoit un qui montre ses
  couleurs. Les modèles s'importent donc de nouveau à l'ouverture du projet : un modèle dont les sommets ont des couleurs les
  montre, comme dans Godot.
- **Les shaders `spatial`** écrivent `RIM`, `RIM_TINT`, `CLEARCOAT`, `CLEARCOAT_ROUGHNESS`, `ANISOTROPY`, `ANISOTROPY_FLOW`,
  `SSS_STRENGTH`, `SSS_COLOR` et `BACKLIGHT`, et lisent `UV2` et la couleur des sommets dans `COLOR`. Avec
  `hint_screen_texture`, `textureLod` donne l'image derrière la surface, plus floue à chaque niveau. Avec
  `hint_depth_texture`, `texture` donne la profondeur, 0 au loin ; `sceneDistance(depth, uv)` la donne en mètres le long de la
  vue, à comparer à `VIEW_DISTANCE`, celle de la surface, et `scenePosition(depth, uv)` donne le point du monde. Écarté : les
  matrices de projection de Godot, dont le calcul change d'une API à l'autre. Un shader qui lit l'un des deux se dessine parmi
  les surfaces mélangées, comme dans Godot. Les `canvas_item` ne les lisent pas encore.
- **Trouvé en chemin** : OpenGL ES calculait en demi-précision ce que la traduction ne précisait pas, et la lumière du ciel s'y
  effondrait sur les cartes récentes et les téléphones, avec des reflets nets sur les surfaces rugueuses. Tout y est désormais
  en 32 bits. `MODEL_MATRIX` était aussi indéfinie dans le `fragment()` d'OpenGL et de WebGPU.

### Les bases 2D (2026-12-17)

Cinq composants, et des modes de mélange, dans les trois moteurs de rendu. Partout où Godot a un équivalent direct, c'est lui
qui donne les noms et le comportement.

- **`Camera2D`**, à côté d'une `Camera`, fait ce que fait celle de Godot : suivi d'une cible, lissage, marges, limites, rotation
  ignorée sous un héros qui roule. Trois différences :
  - une cible se nomme, là où Godot demande de mettre la caméra sous le héros (ce qui marche aussi) ;
  - le décalage s'ajoute avant les limites, pour qu'un regard vers l'avant ne montre pas l'extérieur du niveau ;
  - la secousse est dans le moteur : une force de 0 à 1 que le code ajoute à chaque choc, au carré, qui s'éteint seule. Elle
    passe par-dessus les limites : un niveau de la taille de l'écran ne tremblerait jamais sinon.
- **Elle bouge la vue, pas la scène** : une fois la physique interpolée et les `LateUpdate` passés, elle change les transformations
  du monde de la caméra et de ce qui est dessous, que l'image suivante recalcule. Le Transform garde ce que la scène ou le code
  y met, comme dans Godot, et `center` dit où elle regarde vraiment. `Parallax2D` fait de même pour ce qu'il porte.
- **`Parallax2D`** vient de Godot 4.3 : échelle de défilement, décalage, défilement automatique, répétition. Les copies se comptent
  d'après ce que voit la caméra, au lieu du `repeat_times` de Godot : un écran large n'a rien à régler. Elles suivent leur
  original dans la liste, pour se dessiner au même rang. Dans l'éditeur, rien ne défile, les copies remplissent le cadre de la
  caméra de la scène.
- **`YSort`**, sur un parent, trie ce qui est dessous par la hauteur de ses enfants, comme le `y_sort_enabled` de Godot ; les `YSort`
  imbriqués se fondent, et une `Tilemap` peut trier ses rangées. Chaque enfant direct est un bloc, avec tout ce qu'il porte, et
  l'ordre des sprites n'y vaut qu'à l'intérieur du bloc. Dans Godot, `z_index` casse le tri ; ici, l'épée d'un héros passe
  devant son corps sans passer devant celui d'un autre. Écarté : un réglage par couche de tri, plus simple, mais qui sépare les
  morceaux d'un même personnage.
- **`Line2D` et `Polygon2D`** : angles vifs, coupés ou ronds, bouts, courbe de largeur, dégradé, texture répétée ou étirée ; contour
  creux ou non, couleurs par point, texture tournée. Les angles d'une ligne ne se recouvrent pas, ce qu'une ligne translucide
  montrerait.
- **Des morceaux de sprites** : une forme se découpe en quadrilatères et en triangles, chacun rangé dans la place d'un sprite (mode 3
  de `GpuSprite`). Les mêmes shaders, les mêmes lots, le même tri, la sélection au clic, le contour de sélection, l'éclairage 2D
  et les shaders `canvas_item` marchent donc sans rien de plus, et en OpenGL ES sans tampon de stockage. Écarté : un tampon de
  sommets et un pipeline à part, plus compacts, mais à refaire dans trois moteurs et dans chaque shader de projet. Les couleurs
  des sommets y tiennent sur un octet par canal, en racine carrée.
- **Bords lissés** : un fondu d'un pixel vers l'intérieur, calculé par le shader sur les côtés du contour seulement. Une ligne d'un
  ou deux pixels y perd de sa force : l'option est éteinte par défaut, comme dans Godot.
- **Mélanges** : soustraction, multiplication et alpha prémultiplié s'ajoutent à l'alpha et à l'addition, sur les sprites, les
  tilemaps, les lignes et les polygones, et dans `render_mode` des `canvas_item` (`blend_sub`, `blend_mul`, `blend_premul_alpha`).
  Celui du composant l'emporte sur celui du shader. Deux différences avec Godot : la multiplication suit l'alpha, donc un pixel
  transparent ne noircit rien, et elle ignore la teinte et les lumières 2D, pour qu'une ombre reste la même la nuit. Aucun des deux
  ne change la couleur de fond par défaut du projet, posée après la scène.
- **Dans l'éditeur**, les points se dessinent dans la vue (*Move*, *Add*, *Remove*, *Redraw*) pour `Line2D`, `Polygon2D`,
  `LightOccluder2D` et `PolygonCollider2D`. Les limites et les marges d'une caméra sélectionnée se voient dans la vue.
- **En C#**, `Cameras` donne la caméra du jeu, le point du monde sous un point de l'écran et l'inverse, la secousse et le saut sur la
  cible. En C++, `runtime/Cameras2D.hpp`, et `SystemContext::view` pour la forme de l'image.
- **À dire à la prochaine version** : `Camera2D`, `Parallax2D`, `YSort`, `Line2D` et `Polygon2D` sont désormais des composants du
  moteur. Un composant C# d'un projet qui porte un de ces noms est ignoré, avec une erreur dans la console, et ses scènes le
  lisent comme celui du moteur : le renommer avec la version d'avant, avec `[WasNamed]`, et y réenregistrer ses scènes.
- **Reste à faire** : lire l'écran dans un `canvas_item`, les normal maps sur les lignes et les polygones, et un tri en Y par tuile (avec
  les tuiles avancées).

### L'animation complète (2026-12-17)

**`AnimationPlayer`**, comme celui de Godot, joue des animations dessinées dans l'éditeur sur n'importe quel champ des entités
sous lui. Deux choix de l'utilisateur : les animations vivent dans un fichier partagé, et le lecteur est un composant à lui, à
côté de l'`Animator` des squelettes.

- **Un fichier `.dvxanims`** tient plusieurs animations nommées. Dix portes partagent le même, et il se relit dans Git. Écarté :
  les garder dans la scène, comme le fait Godot par défaut, où chaque copie d'une porte a les siennes.
- **N'importe quel champ** : nombres, vecteurs, couleurs et rotations vont d'une clé à l'autre ; cases, entiers, textes, choix et
  ressources changent sur leur clé. Les uniforms d'instance d'un shader s'animent aussi. Les tweens et les pistes trouvent leurs
  champs par le même code (`FieldAccess`).
- **Chaque clé dit comment aller à la suivante** : tout droit, par paliers, en passant sans angle par les clés, ou par une des
  courbes des tweens. Dans Godot, c'est l'interpolation de la piste et une courbe par clé ; un seul réglage fait ici les deux.
  Une animation en boucle va de sa dernière clé à la première en passant par sa fin : pour un raccord sans couture, il n'y a
  rien à recopier.
- **Les autres pistes** disent un nom au code (`OnAnimationEvent`, comme les clips), jouent un son d'où est l'entité, ou un clip
  d'un `Animator`, ou une animation d'un autre lecteur. `OnAnimationFinished` annonce la fin.
- **Les entités sont nommées par leur chemin** depuis la racine du lecteur, comme dans Godot : le même fichier marche sur chaque copie
  d'un préfab. Renommer ou déplacer une entité dans l'éditeur corrige les pistes des lecteurs de la scène, dans la même étape
  d'annulation.
- **Le code le pilote par ses champs**, comme `SpriteAnimator` : `Play`, `PlayBackwards`, `Enqueue`, `Pause`, `Stop` et `Seek` ne font
  qu'écrire dedans. Redemander l'animation qui joue ne la relance pas, pour pouvoir l'appeler à chaque image.
- **Il passe après les clips et les images des sprites**, avant les tweens, et avant que l'interface soit placée et les transformations
  calculées. Un fondu part des valeurs présentes au démarrage ; il n'y a pas de mélange de plusieurs animations à la fois, ce
  que fait l'`Animator`.

**Dans l'éditeur**, le panneau *Animation* montre le lecteur dès qu'on sélectionne une entité sous lui, et les clips d'un `Animator`
sinon. Une punaise le garde quoi qu'on sélectionne.

- **La pose n'appartient jamais à la scène** : elle y est mise avant les panneaux et retirée une fois l'image extraite. Enregistrer,
  copier, faire un préfab, annuler ou lancer le jeu lisent la scène sans elle. Dans Godot, la pose reste dans la scène, d'où sa
  piste RESET ; Unity la retire, et c'est ce comportement qui est suivi.
- **Ce qu'on change devient une clé** à la tête de lecture, avec les gizmos comme dans l'inspecteur, si le champ a une piste. Avec
  *Enregistrer*, tout champ changé en reçoit une, et garde sa valeur d'avant au début. Godot demande d'appuyer sur la clé à chaque
  fois ; ici, rien de ce qu'on change sous une pose n'est perdu. *Arrêter* rend la scène telle qu'elle est.
- **Les losanges de l'inspecteur** posent et retirent une clé, et disent si le champ en a une à cet instant. La liste des propriétés
  du panneau fait de même pour l'entité sélectionnée.
- **L'annulation est celle de la scène** : le fichier est réécrit à chaque changement, et Ctrl+Z revient dans l'ordre, qu'on ait touché
  à la scène ou aux clés. Un fichier changé ailleurs entre-temps est relu.
- **Les angles** de l'inspecteur choisissent désormais l'écriture qui tourne le moins sur X et Z : un quart de tour et plus sur Y
  s'affichait 180, 75, 180.
- **Exemple** : `assets/scenes/animations.dvxscene` du bac à sable, une petite scène jouée sans aucun code.

**Les morph targets** de glTF et de FBX s'importent avec leurs noms, leurs normales et leurs animations. Elles s'appellent *Blend
Shapes*, comme dans Godot et Unity.

- **Leurs poids sont sur le renderer**, par nom (`blend_shape_names`, `blend_shape_weights`), comme les uniforms d'instance ; une forme
  sans poids garde celui de son fichier. L'inspecteur les montre dans un groupe *Blend Shapes*, avec leurs losanges. Les pistes et
  les tweens les nomment `MeshRenderer.blend_shapes/smile`, et le C# `entity.SetBlendShape("smile", 0.5f)`.
- **Dans un clip, une forme est un os de plus**, nommé d'après le nœud qui montre le maillage puis la forme. Les fondus, les arbres de
  mélange, les couches et leurs masques d'un `.dvxanimator` la mélangent donc sans une ligne de plus : un sourire se pose en
  couche par-dessus une marche. Écarté : des pistes à part, qu'il aurait fallu mélanger une seconde fois.
- **Calculées sur le CPU, et seulement quand un poids change** : chaque objet qui montre une forme reçoit une copie de son maillage, dont
  les sommets ne sont réécrits qu'à ce moment-là ; un visage immobile ne coûte plus rien. C'est le même code pour Vulkan, OpenGL et WebGPU, et
  les ombres, la peau, la sélection et les shaders de projet suivent sans le savoir. Seuls les sommets déplacés sont gardés et
  parcourus. Écarté : le calcul dans les shaders, à écrire trois fois, et impossible en OpenGL ES 3.0 sans ranger les formes dans
  des textures. À revoir si des foules entières parlent en même temps.
- **Un maillage qui montre une forme se dessine en entier** : ses niveaux de détail n'ont pas les formes, et reviennent dès que tous
  ses poids sont à zéro.
- **Les normales** sont celles du fichier pour glTF. Celles des FBX sont souvent écrites à zéro (Blender le fait) : elles sont refaites
  d'après les triangles.
- **Limites** : les vecteurs de mouvement ignorent la déformation, et les formes intermédiaires d'un même canal FBX se réduisent à la
  dernière.
- **Les modèles s'importent de nouveau** à l'ouverture du projet : l'artefact des maillages passe à sa version 7.
- `scripts/make_sample_blob.py` fabrique avec Blender le personnage du bac à sable.

**La cinématique inverse** tient en trois composants, comme les modificateurs de squelette de Godot : `TwoBoneIk` plie un bras ou une
jambe, `ChainIk` courbe une queue ou un tentacule (FABRIK), `LookAtIk` tourne une tête, un œil ou une tourelle.

- **Posés sur la cible** : l'entité du composant est la cible, sauf si un champ en nomme une autre. Ajouter une entité vide, lui
  donner un `TwoBoneIk`, nommer la main : déplacer l'entité déplace la main. Elle s'anime, se parente et se règle comme le reste.
- **Le coude et l'épaule se trouvent seuls** : ce sont les parents de la main. Deux champs les nomment pour les squelettes qui ont des os
  de torsion entre eux. Un squelette qui s'arrête à l'avant-bras, comme beaucoup d'exports, reçoit une entité vide à son bout.
- **Ils tournent ce que montre l'image, jamais la pose** : les transformations du monde changent après l'animation, la physique
  interpolée et les `LateUpdate`, et l'image suivante les recalcule. Rien ne s'accumule, et un rayon lancé du pied pour chercher le
  sol part de la pose animée. Les objets tenus, le son et les particules sous les os suivent.
- **L'éditeur les montre aussi**, sans lancer le jeu : déplacer la cible au gizmo plie le bras. Sélectionner le composant dessine ses os.
- **Le côté du coude** est celui où l'animation le plie, ou celui d'un pôle. Le pli garde son axe : un genou ne se tord pas.
- **`LookAtIk`** a une limite d'angle depuis la pose animée, met un temps à tourner et garde la tête d'aplomb, trois choses sans
  lesquelles elle fait peur. Un œil ou une tourelle 2D prend le plus court chemin (*Upright* éteint).
- **L'ordre** se règle par un nombre : le buste avant les bras qu'il porte.
- **Écarté** : un composant sur le squelette avec une liste d'effecteurs, plus proche de Godot, mais dont la cible reste une entité à
  relier ; et l'écriture dans les Transforms, qui s'accumule d'image en image dès qu'un os n'est pas animé.
- **À dire à la prochaine version** : `TwoBoneIk`, `ChainIk` et `LookAtIk` sont aussi des noms du moteur désormais.
- **Reste à faire** : les pieds posés sur le sol d'eux-mêmes (un rayon et un bassin qui descend), et les limites d'angle par os d'une
  chaîne.
- **À dire à la prochaine version** : `AnimationPlayer` est désormais un composant du moteur. Un composant C# d'un projet qui porte ce
  nom est ignoré : même conseil que pour les composants 2D ci-dessus.

### Aseprite et les sprites (2026-12-17)

Choix de l'utilisateur : **tout dans le fichier** (comme un modèle glTF, plutôt que des fichiers générés à côté), **le découpage
dans un panneau du bas** (plutôt qu'une fenêtre), **les calques fusionnés, séparés en option**.

- **Le fichier `.aseprite` est une texture** : son asset principal est la planche de ses images, et il contient ses sprites et ses
  `SpriteFrames`, réimportés dès qu'il est enregistré dans Aseprite. Il va donc partout où va une texture. Le lecteur suit la
  description publiée par Aseprite : calques, groupes, 19 modes de mélange, cels liés, ordre Z, couleurs indexées, niveaux de
  gris, tilemaps, slices. Il ne demande aucune bibliothèque : stb_image décompresse déjà le zlib des PNG.
- **Une image du fichier, un sprite** de la taille du dessin : rien ne saute d'une image à l'autre. *Rogner* retire les bords
  transparents et déplace les pivots en échange. Une même image n'est rangée qu'une fois, avec ses bords répétés autour d'elle
  pour qu'un filtrage lisse ne prenne pas la couleur de sa voisine.
- **Un tag, une animation** : son sens (aller, retour, aller-retour) déroulé en images, jouée en boucle si le tag ne compte pas
  ses répétitions. Sans tag, une animation `default`. Un cel dont les données disent `event:pas` donne un événement, la
  convention de l'importeur d'Unity.
- **Chaque image a sa durée**, en multiples du rythme de l'animation, comme dans Godot. Les `.dvxframes` la gagnent aussi
  (`durations`, absente quand toutes durent autant, donc les fichiers d'avant ne changent pas).
- **Un slice, un sprite**, avec sa bordure de neuf-tranches et son pivot.
- **Calques séparés** : chaque calque du premier niveau, ou chaque groupe entier, a ses sprites et ses animations. Grouper des
  calques dans Aseprite les garde ensemble. Déposé dans la vue, le fichier fait une entité animée, ou une par calque.
- **Les autres modes** (seul, grille, libre) découpent sa première image comme celle d'un PNG : les planches de tuiles se
  dessinent aussi dans Aseprite.
- **Découpage libre** : `sprite_mode = "free"` et `slices = list(slice("clé", "nom", vec4(x, y, l, h)), …)` dans le `.dvxmeta`. La
  clé garde l'identifiant du sprite quand il bouge ou change de nom, et les cases d'une grille gardent leur numéro : passer de la
  grille au découpage libre ne casse aucune scène. Une clé qui a servi n'est jamais reprise.
- **Le panneau Sprites** garde un brouillon par texture, avec son propre Ctrl+Z, jusqu'à *Appliquer* : réimporter à chaque geste
  aurait recompressé la texture. L'inspecteur montre le sprite choisi. *Découper en cases* et *Trouver les sprites* gardent les
  sprites qu'ils retrouvent.
- **Corrigé en passant** : Ctrl+Z dans le panneau Graphe de shader annulait aussi un changement de la scène.
- **Exemple** : `assets/scenes/sprites.dvxscene` du bac à sable, dessiné par `scripts/make_sample_knight.py`, qui écrit un vrai
  `.aseprite`.
- **Laissé pour plus tard** : les tilesets d'Aseprite importés comme tilesets de Devex (avec les tuiles avancées, projet 6), les
  planches de plusieurs fichiers regroupées à l'import, les profils de couleur du fichier, pris pour du sRVB.

### La lumière en temps réel (2026-12-17)

Choix de l'utilisateur : **tout renvoie la lumière sauf les personnages animés** (plutôt que les seuls objets fixes, comme Godot),
**les ombres des surfaces transparentes sont colorées**, et **les ombres douces sont éteintes par défaut**, comme dans Godot.

**Les ombres douces** s'élargissent en s'éloignant de ce qui les porte, comme celles d'une lumière qui a une taille.

- **Une taille par lumière**, zéro par défaut : `DirectionalLight.angular_size` en degrés (`light_angular_distance` de Godot, le vrai
  soleil fait 0,5°), `PointLight.size` et `SpotLight.size` en mètres (`light_size`). Une scène qui n'y touche pas ne change pas.
- **PCSS** : seize lectures de la carte d'ombre disent à quelle distance se tient ce qui cache la lumière, donc la largeur du bord,
  puis vingt-huit comparaisons mesurent la lumière sur cette largeur. Les lectures tournent à chaque pixel, et à chaque image
  quand l'anticrénelage temporel les mélange. Les tests mesurent la largeur en pixels et la comparent à la géométrie.
- **La pente de la surface est suivie** dans le filtre : une surface reste un plan dans toute projection, et sans cela un filtre
  large trouve la surface elle-même devant le point.
- **Vulkan et WebGPU** partagent `soft_shadow.slang`. **OpenGL les garde nettes** : lire la profondeur d'une carte déjà lue par
  comparaison demande une texture de plus, et OpenGL ES 3.0 n'en a que seize, toutes prises.
- **Corrigé en passant** : l'ombre d'une lampe ne commençait qu'à distance du pied des objets, plus de 60 cm à cinq mètres de la
  lampe. Le décalage qui évite qu'une surface s'ombre elle-même était fixe en profondeur, or la profondeur se tasse au loin. Il
  vaut désormais un texel de la carte, dans les trois moteurs de rendu.

**Les ombres colorées** : une surface transparente ne laissait aucune ombre ; elle teinte désormais la lumière.

- **Ce qui passe** : `(1 − alpha) × mélange(blanc, couleur, 2 × alpha)`. Une vitre presque claire assombrit à peine, un vitrail à
  deux cinquièmes colore franchement. Une surface sans éclairage (*Unshaded*) reste une enseigne et n'ombre rien.
- **Vulkan** garde, à côté de chaque carte d'ombre, une image deux fois moins fine : la couleur qui passe, et dans l'alpha la
  distance de la vitre la plus proche de la lumière, pour ne pas teinter ce qui se tient devant elle. Elle n'existe que si une
  surface transparente porte une ombre, et elle est gardée d'une image à l'autre comme l'ombre. Le brouillard volumétrique la lit
  aussi : des rayons colorés traversent la poussière.
- **La couleur la plus sombre gagne** plutôt que le produit : les deux faces d'une vitre épaisse comptent pour une, ce que les
  tests ont montré (0,36 de lumière au lieu de 0,6).
- **WebGPU et OpenGL** n'ont pas de texture libre : la vitre y cache une part des texels de la carte d'ombre, en damier que le
  filtre lisse. L'ombre est grise, aussi foncée que la vitre arrête de lumière.
- **Les shaders transparents du projet** ne disent pas ce qu'ils laissent passer : ils n'ombrent toujours rien.
- **`cast_shadows`** sur les rendus de maillages, vrai par défaut, comme le *Cast Shadow* de Godot.

**La lumière indirecte** : le composant `GlobalIllumination` fait que les surfaces se renvoient la lumière pendant le jeu. Une lampe
éclaire une pièce par ses murs, une tenture rouge rougit le sol, une porte qui s'ouvre laisse entrer le jour en une à deux secondes.

- **Un composant de la scène**, comme `VolumetricFog`, absent par défaut. Ses champs portent les noms du SDFGI de Godot : `cell_size`,
  `cascades`, `energy`, `bounce_feedback`, `read_sky_light`, `normal_bias`, plus une qualité. Forward+ seulement, comme Godot ;
  les réglages de rendu des téléphones l'éteignent.
- **Des cubes, sans lancer de rayons matériel** : quatre grilles de 128³ cubes autour de la caméra, chacune deux fois plus grossière
  que la précédente. Les maillages y sont dessinés selon les trois axes, leurs fragments écrivant la couleur, la normale et
  l'émission dans un tampon. Le plus grand des entiers gagne, donc le résultat ne dépend pas de l'ordre des triangles. Les
  rayons sautent les blocs vides par masques de 64 bits.
- **Des champs de distance, comme le SDFGI, demandaient une passe de calcul par grille à chaque changement** ; les masques n'en
  demandent aucune, ce qui permet de redessiner une grille à chaque image où un objet bouge.
- **Des sondes, seize par côté**, lancent 64, 128 ou 256 rayons et gardent la lumière et la distance de ce qui les entoure
  (« Dynamic Diffuse Global Illumination », Majercik et al., 2019). Elles sortent des murs, et celles enfermées dans un objet
  s'éteignent. Chaque cube garde la lumière qu'il renvoie des deux côtés : un mur d'un cube d'épaisseur reste noir dedans et
  éclairé dehors.
- **Les fuites** : les distances d'une sonde trompent près des angles et le long des murs. Les cubes tranchent alors : une surface
  demande s'il y en a entre elle et la sonde. Une pièce fermée sous le soleil reste noire, murs de vingt centimètres compris.
- **Une grille par image** : la plus fine une image sur deux, la suivante une sur quatre, et ainsi de suite. Une sonde suit un
  changement sur une demi-seconde de mises à jour, puis fait la moyenne de plus en plus longue : l'image ne grouille pas.
- **Ce qui participe** : maillages, solides, grilles, terrains. Ce qui suit des os reçoit seulement, choix de l'utilisateur, et une
  case par rendu de maillage (`global_illumination`) en écarte les autres. Les surfaces transparentes laissent passer.
- **La lumière précalculée d'un `LightProbeVolume` passe avant**, puis celle-ci, puis le ciel. Un précalcul se fait sans elle.
- **Coût mesuré** : 0,5 ms par image au repos et 0,9 ms quand un objet bouge, sur une RTX 5070 Ti, et 135 Mo de mémoire vidéo,
  rendus deux secondes après la disparition du composant.
- **L'éditeur** continue de dessiner jusqu'à ce que la lumière se pose, puis se repose.
- **Exemple** : `assets/scenes/lighting.dvxscene` du bac à sable, une salle aux vitraux dont la porte s'ouvre et se ferme.
- **Laissé pour plus tard** : les reflets par les cubes (les surfaces lisses gardent les sondes de réflexion et l'écran), la
  lumière indirecte dans le brouillard volumétrique, les sommets déplacés par les shaders du projet, et les herbes des terrains.

### Les tuiles avancées (2026-12-17)

Choix de l'utilisateur : **une entité par calque** (les `TileMapLayer` de Godot 4.3), **la peinture dans un panneau du bas**, **les
tuiles qui posent des préfabriqués** dans ce projet, et **Aseprite seul** pour les imports, sans Tiled ni LDtk.

**La forme des cellules** est un réglage du tileset, comme dans Godot : `TileGridShape` donne une forme (carré, isométrique, carré
décalé d'une moitié, hexagone), une disposition pour les losanges (*diamond* ou *staggered*) et un axe pour les rangs décalés.

- **Toute la géométrie est dans une structure**, en cellules : milieu d'une cellule, cellule sous un point, contour, côtés, coins,
  voisine dans une direction. Le dessin, les collisions, les terrains, l'éditeur et C# la lisent ; aucun n'a de cas à part.
- **Les directions sont nommées comme on les voit** : le côté en haut à droite d'un losange est `TopRight`. Passer un tileset de carré
  à isométrique tourne ses bits de terrain d'un huitième, pour qu'ils restent vers les mêmes cellules.
- **Sur des rangs décalés**, déplacer un dessin d'un nombre impair de rangs changerait sa forme : `moved` et `relativeTo` corrigent
  le pas, et un tampon garde son dessin où qu'on le pose.
- **La taille des tuiles** : étirées sur leur cellule, comme avant, ou de la taille de leur sprite, posées sur le bas de leur cellule.
  Un décalage par tuile descend les blocs dont les côtés passent sous la cellule, et une origine de tri en Y par tuile aussi.

**Les cellules passent de 16 à 32 bits** pour tourner : 14 bits de numéro, deux de retournement, un de transposition, ce qui donne les
huit orientations. Les scènes restent lisibles dans les deux sens tant que rien n'est tourné : un bloc garde ses deux octets par
cellule, et ne s'écrit `x,y,32:` que si une de ses cellules est tournée.

**Les tampons** sont des groupes de cellules nommés, gardés dans le tileset plutôt que dans l'éditeur : toute l'équipe et le code du
jeu les ont (`Tilemaps.PlaceStamp`).

**Les terrains** suivent chaque forme : deux cellules se rencontrent à un point, compté en seizièmes de cellule, et l'algorithme
d'avant compare ces points au lieu de coordonnées de carrés. Les cellules à six côtés s'accordent toujours par les côtés. Un ensemble
peut laisser les pinceaux tourner ses tuiles : cinq pièces font toutes les routes.

**Les préfabriqués** : une tuile peut nommer une scène. `TilePrefabs` la pose sous l'entité de la Tilemap au départ du jeu, avant la
physique et les scripts, tournée comme la cellule. Son identifiant vient de celui de la Tilemap et de la cellule, donc il est le
même chez tous les joueurs d'une partie. Une cellule peinte pendant le jeu pose le sien, une cellule vidée le retire, et ce que le jeu
a détruit ne revient pas. Sous un `YSort`, chacun se trie à sa place, comme une rangée.

**Le coût** : les tuiles dessinées sont gardées d'une image à l'autre, par bloc de 16×16 et par l'empreinte de son texte
(`TilemapCache`) ; peindre une cellule ne refait que son bloc. Les collisions sont construites par parts de 64×64 cellules, et seules
celles qui changent le sont de nouveau.

**Le panneau Tiles** remplace les outils qui étaient sous la Tilemap dans l'inspecteur.

- **Il vient quand on sélectionne une Tilemap** et rend sa place à l'onglet d'avant quand on sélectionne autre chose, sans prendre le
  clavier. Ouvert à la main, il reste.
- **Les pinceaux sont à part de la souris** (`TileBrushes`) : lignes, chemins par les côtés, régions, répétition d'un groupe de tuiles
  depuis la cellule où le trait commence. Les tests les vérifient sur les sept grilles.
- **Éparpiller** tire chaque tuile par une empreinte de la cellule : l'aperçu montre exactement ce qui sera peint.
- **Les calques** sont les Tilemaps sous la même entité, y compris celles qu'un `YSort` regroupe. À la racine d'une scène, des cellules
  d'une autre taille font une autre carte.
- **Tant qu'un outil est en main**, Copier, Coller, Supprimer et Tout sélectionner sont pour les tuiles, et Z, X, C, V tournent et
  retournent, comme dans Godot. Q, W, E et R reposent l'outil.
- **Les tampons s'écrivent dans le fichier du tileset** aussitôt, comme tout ce que son inspecteur change, sans étape d'annulation.

**Aseprite** : chaque tileset d'un fichier devient une texture, des sprites et un tileset Devex, avec les numéros d'Aseprite. Il suit le
fichier et ne se modifie pas dans l'éditeur ; un bouton en fait un `.dvxtileset` du projet, aux mêmes numéros, pour les collisions, les
terrains et les tampons. Une Tilemap peinte avec l'un peut donc prendre l'autre.

**Ce qui change pour les projets** : les tilesets passent au format 4 et les anciens se lisent toujours ; les tilesets et les fichiers
Aseprite sont importés de nouveau. Laissé pour plus tard : la navigation des tuiles (projet 8).

Le bac à sable a une scène de plus, `tiles.dvxscene` : une île isométrique en trois calques avec des torches préfabriquées, une carte
d'hexagones, et des routes faites de cinq pièces tournées. `scripts/make_sample_tiles.py` dessine les images.

## Le web et Android comme Godot les exporte — décidé le 2026-11-29

Trouvé en essayant la 0.13.1 installée, et décidé avec l'utilisateur :

- **Le web dessine avec Compatibility, quelle que soit la méthode du projet**, comme Godot exporte pour le web avec son
  moteur de compatibilité. L'export refusait un projet en Forward+ et demandait de passer tout le projet en Compatibility,
  le jeu de l'ordinateur compris. Il compile désormais lui-même les shaders du projet pour WebGPU, que l'import laisse de
  côté en Forward+ (`webShader` dans `GameExport.cpp`), et le paquet du web dit Compatibility. Choisir Compatibility dans
  le projet reste le moyen de voir, dans l'éditeur, le jeu tel que le navigateur le dessine.
- **Un jeu Android prend tout l'écran**, les barres du système cachées jusqu'à un glissement depuis un bord, comme le mode
  immersif de Godot, quel que soit le mode de fenêtre du projet : un téléphone n'a pas de fenêtres.

## Outils de level design — plan décidé le 2026-11-04

Décidé avec l'utilisateur avant tout code. Le moteur n'avait que des splines pour interpoler les animations.

Les étapes, chacune testée et commitée à part :

1. ✅ **Les chemins** (jalon 105) : `Path3D` et `PathFollower`, comme le Path3D et le PathFollow3D de Godot. Le nom `Path` seul aurait pris
   celui de `System.IO.Path` à tous les fichiers C# des jeux.
2. ✅ **Les blocs CSG** (jalon 106) : unions, soustractions et intersections de formes pour prototyper un niveau, et les routes et
   rails extrudés le long d'un chemin (`CsgPath`).
3. ✅ **La grille** (jalon 107) : poser des pièces sur une grille 3D, comme GridMap.

Les choix :

- **Bézier avec poignées**, comme Godot : précis, et ce que l'utilisateur connaît. Écarté : des points seuls avec une
  courbe Catmull-Rom, plus simple, mais sans autre contrôle de la forme que d'ajouter des points.
- **Les points et les poignées vivent dans le composant**, dans le repère de l'entité : ils se sauvent avec la scène et
  passent par l'historique comme tout champ. Ils restent hors de l'inspecteur, où trois nombres par ligne ne tiennent pas.
- **Trois outils dans l'inspecteur, Move, Add et Remove**, qui prennent le bouton gauche de la vue tant qu'ils sont
  choisis, comme le terrain. Les points se déplacent à leur hauteur, Ctrl les monte ou les descend, et les poignées restent
  alignées sauf avec Maj. Cliquer sur le premier point referme la courbe.
- **`PathFollower` tourne avant la physique**, une fois par image, pour que les corps cinématiques aillent où il les met.
  En session, ce qui a un `NetworkSync` et un autre joueur pour autorité est laissé à ce joueur.
- **La courbe se découpe en 24 segments par arc**, gardés tant que le chemin ne change pas, pour une vitesse régulière.
  C# et le C++ peuvent la lire (`Paths`, `PathCurve`).
- **Manifold pour le CSG**, par vcpkg, comme Godot depuis la 4.4 : robuste sur les cas limites, contrairement au BSP qu'il a
  abandonné. **Calculé à la volée**, dans l'éditeur et au chargement du jeu : rien à oublier de recalculer, et un bloc peut
  changer pendant la partie. Une commande pourra plus tard figer un bloc en mesh.
- **Un composant par forme**, comme les colliders et les nœuds CSG de Godot, plutôt qu'un seul avec un type : l'inspecteur ne
  montre que ce qui compte. Ils partagent `operation`, `material` et `collision`.
- **Le résultat n'est pas un `MeshRenderer` ajouté à la racine**, qui se serait sauvé avec la scène : c'est un composant non
  enregistré, `GeneratedMesh`, que le rendu, la physique et la navigation lisent. Le mesh change d'identifiant à chaque calcul, ce que la
  physique voit comme un autre collider.
- **La palette d'une grille est une scène ordinaire**, dont les entités du haut sont les pièces : elle se modifie dans l'éditeur et
  sert à plusieurs niveaux, sans nouveau type de fichier. Écartés : un prefab entier par case, qui ferait une entité complète par
  case, et un fichier dédié comme le Tileset, avec tout son import et un éditeur de plus.
- **Une pièce tourne par quarts autour de Y**, pas selon les 24 orientations de Godot : c'est ce que demandent les modules posés au sol,
  et un seul nombre dans la case.
- **Chaque case est dessinée comme une instance**, que le rendu trie et cache : rien à refaire quand on peint. Les collisions, elles, sont
  un seul mesh refait quand les cases changent, par le même `GeneratedMesh` que les blocs.
- **Les textures se plaquent depuis le côté que regarde la face**, à un mètre par mètre, dans le repère du solide : elles ne glissent
  pas quand on déplace une forme, et rien n'est à régler pour un prototype.

## Multijoueur — plan décidé le 2026-11-04

Décidé avec l'utilisateur avant tout code. Le moteur n'avait aucun code réseau.

- **Le modèle de Godot** : un joueur héberge, ou un serveur dédié, et les autres le rejoignent par son
  adresse. Le joueur 1 est l'hôte, et chaque objet a une autorité. Sans prédiction au début : un joueur
  gère son propre personnage et voit les autres lissés. Pour la coop et les parties de 2 à 16 joueurs.
  Écartés pour l'instant : le serveur avec prédiction, que ce modèle pourra accueillir, et le rollback,
  qui demanderait une simulation déterministe, physique comprise.
- **ENet** par vcpkg, comme Godot : UDP, messages fiables et non fiables, et Android. Pas de chiffrement
  ni de relais pour traverser les box Internet : une connexion par adresse IP ou en réseau local.
  Écarté : GameNetworkingSockets, plus lourd et plus incertain sur Android.
- **C++ et C# ensemble**, à chaque étape : le cœur en C++, et C# au fur et à mesure, où est écrite la
  plupart du gameplay. Sur Android, seul le C++ en profite tant que le C# n'y tourne pas.

Les étapes, chacune testée et commitée à part :

1. ✅ **La session** (jalon 100) : `net::Multiplayer`, héberger, rejoindre, quitter, qui est là, et des
   messages fiables ou non, que l'hôte fait passer entre clients en garantissant l'expéditeur. Elle vit
   le temps d'une partie : le jeu la lit une fois par image, avant ses pas fixes, et envoie à la fin de
   l'image. `Multiplayer` en C#, `SystemContext::multiplayer` en C++.
2. ✅ **Les appels à distance** (jalon 101) : `[Rpc]` en C#, `GameRegistry::rpc` en C++, avec leurs
   arguments et qui a le droit de les appeler. Décisions ci-dessous.
3. ✅ **La réplication** (jalon 102) : un composant qui fait apparaître les objets chez tous, comme
   `MultiplayerSpawner`, et un qui synchronise leurs champs, comme `MultiplayerSynchronizer`, en passant
   par la réflexion des composants, avec le lissage du côté de ceux qui reçoivent. Décisions ci-dessous.
4. ✅ **Dans l'éditeur** (jalon 103) : lancer plusieurs instances depuis Play, chacune son processus,
   comme « Run Multiple Instances » de Godot. Décisions ci-dessous.
5. ✅ **Un exemple jouable et la documentation** (jalon 104) : deux joueurs dans l'arène du bac à sable.

Les appels à distance, décidés avec l'utilisateur :

- **La forme de Godot en C#** : `[Rpc]` sur une méthode, `Rpc(nameof(Hit), 25)` pour tous,
  `RpcId(joueur, nameof(Hit), 25)` pour un seul, et une erreur claire dans le journal à l'exécution
  quand un appel ne correspond pas à la méthode. Écarté : un générateur de code C# qui donnerait des
  appels typés, comme Unity Netcode, plus sûr mais une pièce de plus à faire tourner à chaque build.
- **Seule l'autorité appelle par défaut**, l'hôte tant que le jeu ne dit pas autre chose
  (`Multiplayer.SetAuthority`) ; `[Rpc(AnyPeer = true)]` ouvre à tous. L'expéditeur refuse et l'explique, et le destinataire revérifie toujours : celui qui
  triche n'obtient rien, et l'hôte ne relaie pas ce qu'il refuse.
- **Un seul tableau des méthodes, dans `net::Multiplayer`**, que C++ et C# remplissent
  (`declareRpc`) : c'est lui qui accepte ou refuse, quels que soient les langages de part et d'autre.
  Le format des appels est le même des deux côtés (`net/Rpc.cpp`, `RpcCodec` en C#), avec le nom
  `Type.Method` et l'identifiant de l'entité, le même sur tous les jeux.
- **`CallLocal` tourne tout de suite dans le langage qui appelle**, comme dans Godot. Vers l'autre
  langage, l'appel attend la lecture suivante du réseau, une image plus tard, car les composants C#
  ne sont entre ses mains que pendant ses propres phases. Un nom appartient à un seul langage.
- Les appels reçus tournent une fois par image, juste avant les systèmes et les composants d'Update.

La réplication, décidée avec l'utilisateur :

- **Les champs se cochent dans l'inspecteur** : `NetworkSync` liste `Transform.position` ou
  `Health.value`, et une case par champ des composants de l'entité, C++ ou C#, sans code. Lire et écrire
  passe par la réflexion : un composant C# a ses champs dans la mémoire native, comme les autres. Écarté :
  un attribut `[Sync]`, qui n'aurait rien montré dans l'inspecteur.
- **Les objets apparaissent comme dans Godot** : tout prefab instancié sous un `NetworkSpawner` par son
  autorité apparaît chez tous, et disparaît chez tous quand il est détruit ; le code d'instanciation est
  le même qu'en solo. L'identifiant de l'instance voyage, et ceux de ses entités en dérivent : les appels
  à distance et les champs les retrouvent. Un objet de la scène détruit n'est pas suivi, comme dans Godot :
  ce qui doit disparaître chez tous passe par un spawner. Écarté : un `Multiplayer.Spawn` explicite.
- **Le mouvement est lissé avec un léger retard** : on garde ce qui arrive et on affiche 100 ms dans le
  passé (`smoothing`), en interpolant. Seul le `Transform` l'est : un autre nombre, comme une vie, ne doit
  pas passer par des valeurs inventées. Pas de prédiction : chacun bouge tout de suite ce qu'il gère.
- **L'autorité vient de l'hôte, et tous suivent** : `SetAuthority` sur l'hôte part chez les autres, nouveaux
  venus compris, couvre ce qui est sous l'entité, et un client ne peut pas la changer. C'est plus simple que
  la règle de Godot, où chaque jeu doit fixer la même : elle s'oublie, surtout pour ceux qui arrivent après.
  Une entité revient à l'hôte quand son joueur part.
- **Valeurs non fiables tant qu'elles changent, fiables quand elles s'arrêtent** : tous les champs d'une entité
  partent ensemble, à `rate` par seconde. Un paquet perdu est remplacé par le suivant, et les dernières valeurs
  arrivent à coup sûr. Pas de différences champ par champ, qu'un paquet perdu rendrait fausses.
- **L'hôte contrôle** ce que les clients envoient : il vérifie l'autorité avant d'appliquer et de transmettre.
  Il garde l'état de la scène, ce qu'il donne à ceux qui arrivent.
- **Un corps géré ailleurs ne simule pas ici** : un `RigidBody` dynamique passe en cinématique tant qu'un autre
  joueur en a l'autorité, et suit ce qu'il reçoit en poussant ce qu'il touche.
- **Pour un client, ce qui est apparu part avec la session.** Le code de changement de scène reste au jeu, par un
  appel à distance par exemple : changer de scène oublie ce que la réplication suivait.

Plusieurs instances depuis Play, décidées avec l'utilisateur :

- **Un menu à côté de Play** : 1 à 4 joueurs, et « Connect them ». Le choix est personnel, avec les autres
  réglages de Play. Écarté : le ranger dans les réglages de l'éditeur, à ouvrir à chaque changement.
- **Connectés tout seuls, ce qui se coupe** : la première héberge sur un port libre, les autres la rejoignent
  avant leur `Start`, et `Host` et `Join` du jeu réussissent sans rien changer : son code reste celui de la
  vraie partie. Coupé, le jeu se connecte lui-même, pour essayer son vrai menu, et `TestInstance` lui dit
  laquelle il est. Écarté : comme Godot, au jeu de tout faire, à chaque essai.
- **Côte à côte** : elles se partagent l'écran de l'éditeur, en fenêtré même si le projet est en plein écran,
  et leur titre dit quel joueur elles sont. Une seule garde les réglages du projet.
- **Chacune démarre quand la précédente est prête** : l'hôte est là pour les autres, et elles ne se disputent
  pas le disque. Toutes les copies de la scène sont faites au clic sur Play, pour jouer la même scène même si
  on la change pendant que la dernière démarre. Si l'une échoue, les suivantes ne partent pas.
- **Pause et Stop agissent sur toutes.** Fermer une fenêtre n'arrête que celle-là, Play finit avec la dernière ;
  fermer l'hôte déconnecte les autres, qui voient `Disconnected`. Les journaux se suivent dans Output, préfixés
  par `[Player 2]`. Le débogueur C# vise la première.
- **Plusieurs jeux ne peuvent pas tourner dans l'éditeur** : à partir de deux, Play passe aux processus séparés,
  même réglé sur Inside Editor.
- **Une partie en pause reste dans la session** : `keepAlive` répond aux autres et relaie entre eux, en gardant
  les événements pour la reprise. Sans lui, les autres la croyaient partie au bout de dix secondes.

L'exemple, décidé avec l'utilisateur :

- **Une scène à part**, `arena_online`, copie de l'arène sans le joueur solo ni ce qui vivrait sa vie sur chaque jeu :
  robots, distributeur, portes à charnières. L'arène reste telle quelle, au prix d'une copie à suivre si elle change.
- **Marcher, sauter et lancer des balles**, en C#, avec un petit menu pour héberger ou rejoindre : apparition, champs
  synchronisés, appels à distance et physique y sont tous. Écarté : un score, plus de code sans rien montrer de plus.

Ce que la faire tourner en vrai a trouvé :

- **Dix secondes de silence, c'était trop court** : la première image d'un jeu qui charge sa scène prenait 15 secondes en
  Debug, et le client était déconnecté. Dans la session, un joueur compte comme parti après 30 secondes, le délai
  d'ENet (`setSilenceLimit`) ; pour rejoindre, 5 à 10 secondes suffisent à savoir que personne ne répond.
- **Un personnage géré ailleurs ne marche ni ne tombe ici**, comme un corps : gravité et vitesse à zéro tant qu'un autre en
  a l'autorité. Et C# n'avait pas accès à la vitesse d'un `CharacterController` 3D, ce qu'il a désormais comme en 2D.
- **Un composant dont l'entité vient d'être détruite ne reçoit plus d'`Update`**, ce qui arrivait quand le code d'un autre
  la détruisait plus tôt dans la même phase.
- **Les vues C# se régénèrent quand le moteur change**, et pas seulement l'outil qui les écrit.

## Réflexions de l'écran (SSR) — 2026-11-04

Décidé avec l'utilisateur avant tout code.

- **Tracées dans le shader des surfaces**, dans `screenReflection` (`shaders/pbr.slang`), plutôt que
  dans une passe à part à demi-résolution ou après la scène comme Godot. Le rendu étant Forward+
  avec une prépasse, chaque pixel n'est éclairé qu'une fois, avec sa vraie normale et sa vraie
  rugosité : normal maps, decals, terrains et shaders des projets sont exacts, et les surfaces
  mélangées, comme le verre, reflètent aussi, ce que Godot ne fait pas. Écartés : une passe à part,
  qui aurait demandé à la prépasse de lire normal maps et rugosité pour toutes les surfaces en
  ignorant decals et shaders des projets ; et la méthode de Godot, qui aurait demandé à tous les
  shaders de surface d'écrire leur spéculaire à part. Le prix : la pleine résolution, sur les seuls
  pixels qui reflètent, et une image de retard sur ce qui bouge.
- **Le rayon est un segment du triple coordonnées de texture et profondeur**, où la profondeur est
  une droite quelle que soit la perspective : la boucle ne lit qu'une profondeur et compare. Ses pas
  s'élargissent en avançant, pour garder les contacts nets et traverser quand même l'écran ; quatre
  demi-pas retrouvent ensuite le point exact. Un rayon qui passe trop loin derrière ce qu'il croise,
  ou qui le prend à revers, continue. Les rayons sur toute la profondeur (Hi-Z) sont une suite
  possible si le coût l'exige : la pyramide de l'élimination garde le plus loin, pas le plus proche.
- **La réflexion remplace ce que les sondes et le ciel reflètent**, dans `environmentLight`, avant le
  Fresnel et l'occlusion : pas de lumière comptée deux fois, et là où le rayon ne trouve rien, le
  repli est déjà là.
- **Les surfaces rugueuses lisent une image floutée**, sans bruit : l'image de la frame précédente à
  demi-taille, avec une chaîne de niveaux, lue selon la largeur du lobe là où le rayon arrive. Elle
  coupe ce qui est trop brillant (le disque du soleil) pour qu'un flou ne l'étale pas. Au-delà d'une
  rugosité de 0,7, plus de réflexion, et aucun coût. Écartés : des rayons aléatoires lissés par le TAA,
  plus réalistes mais bruités sans lui, et des miroirs seulement.
- **La passe Scene teste la profondeur sans l'écrire**, pour que les surfaces la lisent. La validation
  de Vulkan regarde ce qu'un shader peut lire, pas ce qu'il lit : c'est vrai aussi SSR coupé. Seule
  l'herbe écrivait la profondeur là : elle a sa passe, après le ciel, et s'éclaire sans lire l'écran.
  Elle n'est donc pas reflétée, faute d'être dans la profondeur quand les surfaces la lisent.
- **Les réglages sont ceux de l'occlusion ambiante**, sur `Camera` et les volumes de post-traitement,
  plutôt que sur `Environment` comme Godot : `screen_reflections`, une intensité à 0 par défaut comme
  `ssr_enabled` de Godot, et `screen_reflection_steps`, `_fade_in`, `_fade_out` et `_depth_tolerance`.
  Les fondus sont les puissances de Godot, mais le rayon parcourt tout l'écran au lieu d'un pixel par
  pas : `fade_out` vaut 0,5 et non 2. Seule la vue principale reflète, comme pour le brouillard.

Coût mesuré : 0,85 ms sur une RTX 4060 à 720p, presque tout l'écran reflétant (voir
[les performances](performances.md)).

## Play dans un processus séparé — 2026-11-03

Play lance par défaut `devex-player`, à côté de l'éditeur, avec le projet et une copie de la
scène courante sous `.devex/play/<UUID>/`. Les changements non enregistrés sont inclus sans
modifier la scène source ni la scène de démarrage du projet. L'identifiant de la scène d'origine,
la langue de test et l'attente éventuelle du débogueur sont transmis dans `session.dvx`.

L'éditeur supervise le processus par deux pipes : commandes courtes sur stdin, états et journaux
structurés sur stdout. Le texte DVX échappe les messages multilignes et conserve les niveaux et
catégories. Les lectures sont bornées pour laisser l'interface répondre même à un jeu bavard.
Pause, reprise, pas physique et Stop agissent sur le lecteur. Stop laisse deux secondes au jeu
pour fermer normalement, puis termine un processus bloqué. La fermeture du pipe du parent fait
quitter le lecteur ; la fermeture de l'éditeur ou le changement de projet arrête aussi la partie.
Une sortie anormale conserve son instantané et ses logs ; une sortie normale nettoie sa session.

Le jeu dispose de ses propres mondes, de .NET et de son rendu. Le débogueur C# cible le PID réel
de `devex-player` ; l'attente du débogueur retarde Start et la simulation. L'éditeur continue
d'éditer son document, et son inspecteur et son profiler décrivent toujours ce document et son
rendu. Le réglage personnel **Compilation > Play > Run Game > Inside Editor** conserve les vues
Scene/Game et l'inspection du jeu intégré. Les callbacks d'une application C++ personnalisée de
l'éditeur ne sont exécutés que dans ce mode ; le lecteur exécute le module de jeu du projet.

L'isolation porte sur l'exécution de la partie. L'éditeur charge encore les types C++/C# pour
son inspecteur : les erreurs dans l'enregistrement natif de ces types ou dans le moteur lui-même
ne sont pas isolées par ce lancement. Un inspecteur et un profiler distants restent à ajouter.

`ApplicationConfig::editorSession` est réservé au lecteur supervisé ; vide, il garde le
comportement autonome ou exporté. Ce changement de structure porte l'API native à **41** et
demande la recompilation des modules C++. Construire `devex_editor` construit aussi
`devex_player` quand les deux cibles sont activées. Voir [l'utilisation](editor-play.md).

## Addons locaux et commandes d'éditeur — 2026-11-03

Un package est un dossier de sources décrit par `addon.dvxaddon` (format 1 : id stable, nom,
version, auteur, description et licence). L'installation prépare le package dans un sous-dossier
unique de `.devex/addon-install`, refuse les liens et les destinations occupées, puis déplace son
contenu dans `assets/addons/<id>` et son code dans `code/addons/<id>`. Le pipeline d'import et les
compilateurs existants les prennent en charge, avec leurs `.dvxmeta` et UUID. Le dossier source
reste intact. Les caches d'IDE et de compilation ne font pas partie du code installé.

Project Settings possède un onglet Addons, qui montre les manifestes invalides et enregistre
l'activation des outils dans les sections `[addon id="..." enabled=true]` du projet. Le contenu
et les composants restent disponibles quand ses outils sont désactivés. Ce changement de Project
porte l'API native à 42 ; le bootstrap .NET passe à 28 pour l'invocation des commandes d'éditeur.

La première API d'extension est `[EditorCommand(id, nom)]` sur une méthode C# publique, statique,
synchrone et `void(EditorContext)`. Le chargement de l'assembly décrit ses commandes ; seuls les
addons installés, valides et activés exposent leurs commandes dans Editor > Addon Tools. Elles
reçoivent une copie de la scène et sa sélection, sans exécuter les phases de jeu. Une réussite
applique un changement de scène annulable ; une exception abandonne la copie et écrit dans Output.
Les instantanés d'historique sont du texte, pour ne pas retenir les pools d'un module déchargé.
Les fichiers externes qu'une commande écrit ne font pas partie de cette annulation.

Le catalogue en ligne, les archives, les mises à jour, les dépendances, les panneaux personnalisés
et les plugins natifs autonomes sont des suites de cette base. Voir [l'API et l'exemple](addons.md).

### Le chemin complet des addons (décidé le 3 novembre 2026)

La base s'arrêtait à copier un dossier local : rien ne menait à la documentation, on écrivait le
manifeste à la main, on ne pouvait ni retirer ni mettre à jour un addon, et rien ne permettait de le
publier. L'ordre retenu, à la manière de Godot :

1. ✅ **Rendre le local complet** (ci-dessous).
2. **Empaqueter** : Export Addon en zip, installation depuis un zip, manifeste enrichi (version du
   moteur, dépendances, catégorie, icône, version comparable). Le moteur n'a pas encore de lecteur de zip.
3. **Le catalogue** : un onglet AssetLib à côté de 2D, 3D et Script, avec recherche, fiche,
   téléchargement vérifié par SHA-256 et avertissement si l'addon contient du code. Le moteur n'a pas
   encore de client HTTP. Hébergement recommandé, à confirmer à cette étape : un dépôt GitHub public
   tenant un index, les zips restant dans les releases de leurs auteurs, et une publication par pull
   request vérifiée par la CI. C'est gratuit et sans comptes à gérer ; un vrai site pourra servir le
   même index le jour où il faudra des notes ou des ventes.
4. **Étendre l'API** : panneaux, inspecteurs, gizmos, activation et désactivation. À cadrer.

**Étape 1, faite** :

- **Create Addon...** crée l'addon en place, comme le fait Godot sous `res://addons`, avec son
  manifeste, un README et, au choix, une classe C# de commande ouverte dans Script. Ses outils sont
  activés d'office, puisqu'on travaille dessus ; ceux d'un addon installé restent désactivés.
- **Un dossier partagé reste le format de package** tant que le zip n'existe pas : **Export to
  Folder...** remet le contenu et le code dans la disposition d'un package, ce qui ferme la boucle
  entre deux projets dès cette étape.
- **Une seule vérification avant copie**, `previewAddon`, que la fenêtre et `installAddon` ou
  `updateAddon` partagent : UUID en double avec le projet ou dans le package, `DEVEX_GAME_MODULE`,
  dossier situé dans le projet. Les noms de composants C# ne sont pas vérifiés ici : il faudrait lire
  le C# à la main, alors que le chargement du code les signale déjà.
- **La mise à jour remplace tout ou rien** : l'ancienne version passe dans le dossier de préparation
  le temps de poser la nouvelle, et revient en cas d'échec. Elle ne fusionne pas les changements
  locaux, et la fenêtre le dit.
- **La désinstallation passe par `deleteFileSystemPath`**, comme une suppression dans FileSystem, pour
  fermer les onglets concernés et tenir la base d'assets à jour. Elle est définitive, comme elle.
- **La carte ne montre Editor Tools qu'à un addon ayant des commandes**, et les liste. Sans commande,
  elle dit comment en ajouter une. Une commande dont l'id ne correspond à aucun addon est signalée
  dans Output plutôt que de manquer sans explication au menu.
- **Le bouton Guide ouvre la documentation sur GitHub** (`Platform::openUrl`), les fichiers `docs/`
  n'étant pas livrés avec l'éditeur.

## Questions ouvertes

À trancher le moment venu, pas avant :

- **Systèmes** : exécution en parallèle, dépendances déclarées entre systèmes, systèmes actifs
  aussi en édition, ressources globales du jeu.
- **C#** : listes de structures et dictionnaires, champs de type composant (`public Door Door;`),
  systèmes C++ appelant du code C#, bouton Debug qui lance l'IDE, `dotnet` embarqué pour les
  machines sans SDK, édition du code dans l'éditeur, copie limitée aux champs changés entre les
  phases, export vers d'autres plateformes du runtime .NET (Android : NativeAOT ou Mono, après la
  première version en C++, voir *Android*).
- **Isolation du code du jeu, la suite** : inspection et profilage à distance du lecteur ;
  pause du jeu sur la première exception, comme le débogueur de Godot ; rapport d'un plantage
  ouvert à sa ligne dans l'éditeur de code.
- **Physique** : articulations en rotule et à six degrés de liberté, moteurs vers une position,
  articulations éditées à la souris dans la vue, véhicules, ragdolls, matériaux physiques par
  collider, marqueurs de modification pour les grandes scènes, simulation dans l'éditeur (mode
  Simulate), débogage visuel des contacts, pool de jobs de Jolt fusionné avec `core::JobSystem`.
- **Physique 2D, la suite** : articulations roue et souris, chaînes de
  segments pour les contours, polygones concaves découpés, matériaux par forme et par tuile,
  descendre d'une corniche (bas + saut), contacts des personnages avec le décor statique, lancers
  de formes et requêtes par boîte, vitesse horizontale constante sur les pentes, saut à hauteur
  variable, plateformes cinématiques qui poussent les personnages de côté, monde 2D créé
  seulement si la scène en a besoin, simulation dans l'éditeur.
- **Navigation, la suite** : liens hors maillage (sauts, échelles, *NavMeshLink*), zones et coûts
  de passage, plusieurs tailles d'agents (plusieurs surfaces actives à la fois), cuisson pendant le
  jeu et tuiles recuites autour d'un changement, cuisson sur un worker avec sa progression,
  géométrie des maillages rendus comme source, obstacles qui ne découpent pas
  (évitement seul), agents portés par les plateformes mobiles, root motion qui conduit l'agent,
  essai d'un chemin dans l'éditeur hors jeu, cuisson automatique à l'enregistrement.
- **Préfabs** : retirer un composant ou une entité du préfab dans une instance, variantes
  explicites (une instance à la racine d'un préfab en fait déjà une), onglet ouvert sur le préfab
  d'une instance avec son contexte, édition des entités d'une instance sur place (Godot *Editable
  Children*), mise à jour des instances pendant le jeu, modifications vers des entités retirées
  gardées au lieu d'être abandonnées.
- **Export** : macOS, export vers un autre système que celui de l'éditeur, export incrémental et paquets de mise à jour ou de
  contenu additionnel, signature de l'exécutable et installeur, retrait des bibliothèques qu'un jeu
  n'utilise pas, cuisson des textures par plateforme, export sans build Release du moteur (paquet
  d'un moteur distribué).
- **Audio** : streaming depuis le disque, occlusion,
  budget de voix, plusieurs écouteurs, intégration optionnelle de FMOD/Wwise.
- **Éditeur de texte** : étendre le client LSP (clangd, csharp-ls) avec les code actions, le
  renommage sémantique et les semantic tokens ; repli de code, multi-curseur, sélection par colonnes,
  retour à la ligne automatique, tabulations alignées sur des colonnes plutôt que d'une largeur
  fixe, et recherche dans tout le projet.
- **Machines à états, la suite** : sous-machines et arbres imbriqués, couches synchronisées (les
  états d'une autre couche, à leur rythme), poses de référence choisies des couches additives,
  masques partagés entre contrôleurs, transitions interrompues par d'autres, conditions sur la fin d'un état, temps de sortie par
  boucle, arbres 2D directionnels simples, courbes de fondu, aperçu d'un état dans l'éditeur hors
  jeu, états communs à plusieurs contrôleurs (overrides d'Unity), valeurs des paramètres gardées
  dans les sauvegardes.
- **Animation** : cinématique inverse, morph targets, colliders et rayons suivant la pose
  préparée en compute, réutilisation d'un clip entre squelettes différents (retargeting),
  compression des courbes.
- **Sauvegardes, la suite** : écriture sur un worker pour les grosses scènes, compression et
  signature des fichiers des jeux exportés, sauvegardes dans le nuage des plateformes, état en
  cours de la physique et des animations, champs privés marqués à garder, migrations déclarées
  par version, plusieurs miniatures ou une taille choisie, entreprise (`organization`) dans les
  réglages du projet pour le dossier du joueur.
- **Tuiles, la suite** : terrains qui partagent une tuile entre deux ensembles, annulation dans
  l'inspecteur d'un tileset, aperçu du remplissage par terrain, tuiles tournées d'un
  quart de tour, tampons de plusieurs tuiles et palette de morceaux de carte, grilles isométriques
  et hexagonales, plusieurs contours et trous de collision par tuile, cartes découpées en morceaux pour le
  culling et l'envoi au GPU gardé d'une image à l'autre, calques de la même carte, tuiles faites de
  préfabs.
- **Éclairage 2D, la suite** : textures de lumière (formes autres qu'un disque), lumières qui
  soustraient ou mélangent, couleur des ombres, formes d'occultation par tuile autres que la case
  entière, occulteurs qui ne s'ombrent pas eux-mêmes, cartes spéculaires, particules éclairées et
  qui font de l'ombre, édition des contours des occulteurs à la souris, distances d'ombre tracées
  sur le GPU pour les grandes cartes, contours des tuiles gardés d'une image à l'autre.
- **2D, la suite** : atlas de plusieurs fichiers regroupés à
  l'import, aimantation au pixel (pixel perfect), ordre par Y pour les vues de dessus, sprites
  écrits dans la profondeur (découpés à l'alpha), animations de
  n'importe quel champ par des clips (comme Unity), culling des
  sprites par lots plutôt qu'un à un.
- **Particules, la suite** : simulation sur le GPU pour les très grands nombres, éditeur de
  dégradés de couleur plutôt que deux couleurs, particules faites de maillages, lumières portées
  par les particules, ombres qu'elles projettent, collisions contre la profondeur de l'écran,
  forces de zone (vent, attracteurs), vitesse limitée et orbites, bruit plus riche (curl),
  sous-émetteurs multiples, culling des émetteurs hors de la vue et niveaux de détail, particules
  en mouvement pour l'anticrénelage temporel (vecteurs de mouvement), aperçu de l'éditeur limité à
  la sélection.
- **Tweens et coroutines, la suite** : arrêt par jeton qui passe par les `finally`, coroutines qui
  survivent au rechargement du code, ordre ou remplacement quand deux tweens écrivent le même
  champ (aujourd'hui leur ordre n'est pas défini), temps réel et échelle du temps (ralenti, tweens
  des menus qui jouent pendant une pause du jeu), tweens le long d'un chemin et de textes (compteur
  qui défile), aperçu d'un `Tweener` et d'une courbe hors du jeu, annulation dans l'éditeur de
  courbes, icône propre aux courbes.
- **Entrées, la suite** : plusieurs joueurs sur un même écran (appareils attribués à un joueur),
  souris et molette comme axes (regarder, zoomer), modificateurs (inverser, échelle, courbe),
  combinaisons (Ctrl+S) et appuis longs ou doubles, navigation de l'interface par les actions,
  conflits signalés à la réaffectation, glyphes des boutons selon la manette, vibrations.
- **Traductions, la suite** : fichiers PO (gettext) et pluriels, contextes d'une même clé, texte
  bidirectionnel pour l'arabe et l'hébreu, assets remplacés par langue (images, sons), pseudo-
  localisation pour repérer les textes non traduits, extraction des clés des scènes et du code vers
  une table, polices de repli quand une police n'a pas les caractères d'une langue.
- **UI des jeux, la suite** : transitions et animations d'éléments, position de la fenêtre de la
  méthode de saisie sous le curseur dans les jeux, polices de repli pour les écritures non cuites,
  texte bidirectionnel et écritures complexes, sélection d'un mot au double clic, annulation dans
  un champ, édition des thèmes dans l'éditeur, infobulles stylées par le thème du canevas plutôt
  que par l'`UiWorld`, sous-menus ouverts au survol et navigation au clavier dans les menus,
  sélection multiple dans les listes, arbres virtuels tout faits (FileSystem aplatit le sien),
  recherche dans une liste déroulante, aperçu d'un glisser fait d'un élément plutôt que d'une
  étiquette, défilement automatique d'une liste quand on glisse près de son bord, texte en lecture
  seule sélectionnable tout fait (l'Output fait le sien).
- **Confort de l'éditeur, la suite** : le portage sur Devex UI est terminé, y compris l'inspecteur,
  le dockspace et les menus ; FileSystem montre déjà les miniatures et les aperçus au survol.
  Restent des popups qui sortent de la fenêtre de l'éditeur (fenêtres du système, comme chez Godot),
  la sélection de plusieurs fichiers dans FileSystem et leur glisser ensemble ; dans la fenêtre
  de création, les descriptions et les icônes des composants
  du jeu (tirées des commentaires de leur code), et des préréglages faits de préfabs du projet ; un
  panneau redessiné seulement quand il change ; les polices de l'éditeur
  cuites une fois et gardées en cache plutôt qu'à chaque lancement.
- **Bureaux Linux, la suite** : entrée retirée quand un jeu est supprimé ou déplacé, identifiant
  d'application plus sûr que le nom de l'exécutable (deux jeux nommés pareil partagent l'entrée) ;
  paquets Flatpak et AppImage écrits par l'export ; couleur du thème sur la barre de libdecor
  (greffon à soi ou barre intégrée) ; minidumps (Breakpad, Crashpad) ; noms des fonctions et des
  lignes sans binutils ; association des `.dvxproj` à l'éditeur (type MIME).
- **CI, la suite** : macOS ; Clang à côté de GCC sous Linux ; les tests `[gpu]` de Windows sur un
  rendu logiciel (WARP n'a pas Vulkan : SwiftShader) ou une machine avec GPU ; cache de
  compilation (sccache) ; éditeur et lecteur publiés en artefacts à chaque version.
- **Profileur** : export vers Perfetto (format de trace de Chrome), compteurs dans la chronologie
  (draw calls, mémoire, images par seconde), mémoire réellement allouée (VMA, tas du processus,
  GC de .NET), recherche d'une zone et moyenne sur plusieurs images, comparaison de deux captures,
  capture enregistrée dans un fichier, profilage d'un jeu exporté à distance.
- **Chargement asynchrone, la suite** : file de transfert dédiée pour les copies, streaming des
  gros niveaux (charger et décharger par zones), décodage des sons et des animations sur les
  workers, construction de la scène elle-même (et de ses préfabs) hors du thread principal,
  cuisson de l'IBL sans attente, priorités (ce qui est proche de la caméra d'abord),
  déchargement des assets qui ne servent plus.
- **Textures partagées** : une image utilisée par un modèle et présente dans le projet est
  importée deux fois ; relier les deux demandera de connaître son rôle (couleur, normale).
- **Import 3D, la suite** : caméras et lumières des fichiers,
  matériaux par instance, rétablir les chemins absolus
  des images, modèles placés qui suivent leur fichier (préfabs de modèles), options d'import
  des animations (découpage d'une pile en clips, fréquence d'échantillonnage).
- **Autres plateformes de textures** : ASTC ou Basis Universal pour le mobile, produits à l'export.
- **Culling** : dessin indirect compté (`vkCmdDrawIndexedIndirectCount`) dans un buffer d'indices partagé pour un
  seul dessin par vue, instances gardées sur le GPU d'une frame à l'autre plutôt que recopiées, et
  hiérarchie spatiale pour les très grandes scènes ; réduction du nombre d'os selon le niveau,
  fondus entre LODs, groupes de niveaux créés par l'artiste, déformation différée des personnages
  occultés quand leurs ombres n'en ont pas besoin,
  budget mémoire explicite et choix adaptatif entre skinning compute et par dessin.
- **Ombres locales** : filtrage plus doux (PCSS), tuiles gardées une à une (aujourd'hui l'atlas est
  gardé entier ou redessiné entier), et ombres des surfaces transparentes.
- **Réflexions locales** : sondes recapturées pendant le jeu (au chargement, à la demande), plusieurs
  rebonds entre sondes, sondes en clusters pour les grandes scènes, compression BC6H des captures.
- **Lumière indirecte, la suite** : validité des sondes cuites dans un mur (part de faces arrière
  vues), visibilité par profondeur des sondes (comme DDGI), volumes et sondes mis à jour pendant le
  jeu, lightmaps (second jeu d'UV à l'import, dépliage), objets émissifs qui éclairent par la
  cuisson avec leur propre réglage, cuisson sur un worker avec sa progression dans la barre
  d'état.
- **Transparence** : résolution sans tri (OIT pondéré) pour les surfaces qui s'entrecroisent,
  ombres des surfaces transparentes, tri par triangle plutôt que par instance.
- **Post-traitements** : mise à l'échelle temporelle (rendu sous la résolution de l'écran),
  occlusion ambiante par cônes plutôt que par points, bokeh en forme de lames du diaphragme,
  profondeur de champ de premier plan en pleine résolution, courbes et roues de couleurs.
- **Shaders, la suite** : `light()` pour les `canvas_item`, simulation des
  particules sur le GPU (`start()` et `process()`), traînées dessinées par un shader, lecture de
  l'image par les `canvas_item` (`hint_screen_texture` en 2D), uniforms globaux
  (`global uniform` et réglages du projet), `#include` et modules partagés entre shaders, matrices
  en uniforms.
- **Événements d'animation, la suite** : valeurs passées avec le nom (un nombre, un texte, comme
  les arguments des pistes de Godot), événements posés sur les états d'une machine plutôt que sur
  les clips, composant qui les reçoit choisi ailleurs que sur l'entité de l'animateur, annulation
  dans le panneau Animation, événements des clips qui s'estompent pendant un fondu, page des
  événements d'un clip dans l'inspecteur de son modèle.
- **Valeurs par objet, la suite** : `instance uniform` pour les émetteurs de particules, valeurs
  par instance montrées pour plusieurs entités choisies ensemble, matériau propre à un objet
  (copie à la Unity, ou `material_override` de Godot), valeurs d'un sous-maillage seul, uniforms
  qu'un matériau a reçus du code montrés dans son inspecteur pendant le jeu.
- **Graphes de shaders, la suite** : aperçu du résultat sur chaque nœud, varyings entre
  `vertex` et `fragment`, sous-graphes réutilisables, commentaires et cadres, nœuds de plus
  (triplanaire, dérivées, transformations entre espaces, textures de la scène), sélection de
  plusieurs nœuds, copier-coller entre graphes, erreurs montrées sur les ports plutôt que sur le
  nœud, éditeur de code multiligne pour les expressions.
- **Écran 2D, la suite** : poignées des éléments tournés ou mis à l'échelle, aimantation et
  repères, sélection des éléments au rectangle, aperçu à plusieurs résolutions, textes liés
  (`UiBinding`) montrés hors du jeu, canevas cachés montrés à la demande, gizmos au-dessus de
  l'interface, interfaces placées dans le monde 3D (canevas en espace monde).
- **Éditeur** : partage et forme du jeu intégré gardés d'une session à
  l'autre, statistiques par vue, pivot au centre de la sélection (mode *Center* de
  Unity), listes éditées à plusieurs, entités masquées aussi dans l'écran 2D, entité active ou
  non pour le jeu (`SetActive` de Unity), déplacement au clavier dans l'arbre.
- **Apparence** : thèmes enregistrables en fichiers, icône de projet choisie par projet, polices
  pour le chinois, le japonais et le coréen (Noto CJK), barre de titre intégrée à l'éditeur.
