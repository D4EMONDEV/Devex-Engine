# C# API reference

<!-- Generated from Devex.Managed.dll and its documentation comments by tests/managed/ApiProbe: do not edit by hand. DEVEX_UPDATE_DOCS=1 ctest -R csharp_reference writes it again. -->

What the C# code of a game calls in `Devex.Managed`, type by type. The views of the components written in C++ (`entity.Get<PointLight>()`) are here too, their fields as properties: their values are described in the [components reference](components.md).

## Contents

- `Devex`: [AngleAttribute](#angleattribute), [Animation](#animation), [AnimationEvent](#animationevent), [AnimationPlayer](#animationplayer), [AnimationPlayers](#animationplayers), [Animator](#animator), [AssetId](#assetid), [AssetTypeAttribute](#assettypeattribute), [Assets](#assets), [Atmosphere](#atmosphere), [Audio](#audio), [AudioGroupAttribute](#audiogroupattribute), [AudioListener](#audiolistener), [AudioSource](#audiosource), [AudioSourceAttenuation](#audiosourceattenuation), [BlendShapes](#blendshapes), [BoxCollider](#boxcollider), [BoxCollider2D](#boxcollider2d), [Camera](#camera), [Camera2D](#camera2d), [CameraAntialiasing](#cameraantialiasing), [CameraProjection](#cameraprojection), [CameraTonemapper](#cameratonemapper), [Cameras](#cameras), [Canvas](#canvas), [CanvasModulate](#canvasmodulate), [CanvasScaleMode](#canvasscalemode), [CapsuleCollider](#capsulecollider), [CapsuleCollider2D](#capsulecollider2d), [ChainIk](#chainik), [CharacterController](#charactercontroller), [CharacterController2D](#charactercontroller2d), [CircleCollider2D](#circlecollider2d), [ColorAttribute](#colorattribute), [Component](#component), [Contact](#contact), [ContactPhase](#contactphase), [Coroutine](#coroutine), [CoroutineAwaiter](#coroutineawaiter), [CsgBox](#csgbox), [CsgBoxOperation](#csgboxoperation), [CsgCombiner](#csgcombiner), [CsgCombinerOperation](#csgcombineroperation), [CsgCylinder](#csgcylinder), [CsgCylinderOperation](#csgcylinderoperation), [CsgPath](#csgpath), [CsgPathOperation](#csgpathoperation), [CsgSphere](#csgsphere), [CsgSphereOperation](#csgsphereoperation), [Curves](#curves), [CylinderCollider](#cylindercollider), [Decal](#decal), [DirectionalLight](#directionallight), [DirectionalLight2D](#directionallight2d), [DistanceJoint](#distancejoint), [DistanceJoint2D](#distancejoint2d), [Ease](#ease), [EditorCommandAttribute](#editorcommandattribute), [EditorContext](#editorcontext), [Entity](#entity), [Environment](#environment), [FixedJoint](#fixedjoint), [FixedJoint2D](#fixedjoint2d), [Fog](#fog), [FogVolume](#fogvolume), [FogVolumeShape](#fogvolumeshape), [Game](#game), [GameSystemAttribute](#gamesystemattribute), [GlobalIllumination](#globalillumination), [GlobalIlluminationQuality](#globalilluminationquality), [Globals](#globals), [GridCoordinates](#gridcoordinates), [GridMap](#gridmap), [Grids](#grids), [GroupAttribute](#groupattribute), [HiddenAttribute](#hiddenattribute), [HingeJoint](#hingejoint), [HingeJoint2D](#hingejoint2d), [IComponentView<TSelf>](#icomponentviewtself), [Input](#input), [InstanceShaderParameters](#instanceshaderparameters), [JointBreak](#jointbreak), [Key](#key), [LightOccluder2D](#lightoccluder2d), [LightProbeVolume](#lightprobevolume), [Line2D](#line2d), [Line2DBeginCap](#line2dbegincap), [Line2DBlend](#line2dblend), [Line2DEndCap](#line2dendcap), [Line2DJointMode](#line2djointmode), [Line2DTextureMode](#line2dtexturemode), [Localization](#localization), [Log](#log), [LookAtIk](#lookatik), [LookAtIkAxis](#lookatikaxis), [ManagedComponentAccess](#managedcomponentaccess), [Materials](#materials), [MeshCollider](#meshcollider), [MeshRenderer](#meshrenderer), [MeshVertex](#meshvertex), [Meshes](#meshes), [MouseButton](#mousebutton), [MouseMode](#mousemode), [Multiplayer](#multiplayer), [MultiplayerState](#multiplayerstate), [NativeComponentAccess](#nativecomponentaccess), [NativeEntityList](#nativeentitylist), [NativeList<T>](#nativelistt), [NativeStringList](#nativestringlist), [NavMeshAgent](#navmeshagent), [NavMeshAgentAvoidance](#navmeshagentavoidance), [NavMeshObstacle](#navmeshobstacle), [NavMeshObstacleShape](#navmeshobstacleshape), [NavMeshSurface](#navmeshsurface), [Navigation](#navigation), [NetworkSpawner](#networkspawner), [NetworkSync](#networksync), [Parallax2D](#parallax2d), [ParticleEmitter](#particleemitter), [ParticleEmitterBlend](#particleemitterblend), [ParticleEmitterRenderMode](#particleemitterrendermode), [ParticleEmitterShape](#particleemittershape), [ParticleEmitterSpace](#particleemitterspace), [ParticleEmitterSubEmitOn](#particleemittersubemiton), [Particles](#particles), [Path3D](#path3d), [PathFollower](#pathfollower), [PathFollowerEnd](#pathfollowerend), [Paths](#paths), [Physics](#physics), [Physics2D](#physics2d), [PhysicsLayerAttribute](#physicslayerattribute), [PlayerSettings](#playersettings), [PointLight](#pointlight), [PointLight2D](#pointlight2d), [Polygon2D](#polygon2d), [Polygon2DBlend](#polygon2dblend), [PolygonCollider2D](#polygoncollider2d), [PostProcessVolume](#postprocessvolume), [Prefabs](#prefabs), [ProfileScope](#profilescope), [Profiler](#profiler), [ProjectSettings](#projectsettings), [Quat](#quat), [RayHit](#rayhit), [RayHit2D](#rayhit2d), [ReflectionProbe](#reflectionprobe), [ReflectionProbeResolution](#reflectionproberesolution), [RigidBody](#rigidbody), [RigidBody2D](#rigidbody2d), [RigidBody2DType](#rigidbody2dtype), [RigidBodyType](#rigidbodytype), [RpcAttribute](#rpcattribute), [SaveSlot](#saveslot), [Saves](#saves), [Scene](#scene), [Screen](#screen), [SkinnedMeshRenderer](#skinnedmeshrenderer), [SliderJoint](#sliderjoint), [SliderJoint2D](#sliderjoint2d), [SphereCollider](#spherecollider), [SpotLight](#spotlight), [SpriteAnimations](#spriteanimations), [SpriteAnimator](#spriteanimator), [SpriteRenderer](#spriterenderer), [SpriteRendererBlend](#spriterendererblend), [SpriteRendererDrawMode](#spriterendererdrawmode), [Sprites](#sprites), [SystemPhase](#systemphase), [Terrain](#terrain), [TerrainHit](#terrainhit), [Terrains](#terrains), [Textures](#textures), [TileCollision](#tilecollision), [Tilemap](#tilemap), [TilemapBlend](#tilemapblend), [TilemapCollider2D](#tilemapcollider2d), [Tilemaps](#tilemaps), [Time](#time), [Touch](#touch), [TrailRenderer](#trailrenderer), [TrailRendererBlend](#trailrendererblend), [Transform](#transform), [Tween](#tween), [TweenHandle](#tweenhandle), [TweenLoop](#tweenloop), [TweenSequence](#tweensequence), [TweenSpec](#tweenspec), [Tweener](#tweener), [TweenerEase](#tweenerease), [TweenerLoop](#tweenerloop), [TwoBoneIk](#twoboneik), [Ui](#ui), [UiBinding](#uibinding), [UiButton](#uibutton), [UiColorPicker](#uicolorpicker), [UiContextMenu](#uicontextmenu), [UiDragSource](#uidragsource), [UiDrop](#uidrop), [UiDropTarget](#uidroptarget), [UiDropdown](#uidropdown), [UiFoldout](#uifoldout), [UiImage](#uiimage), [UiInput](#uiinput), [UiLayout](#uilayout), [UiLayoutAlign](#uilayoutalign), [UiLayoutKind](#uilayoutkind), [UiLine](#uiline), [UiLineArrow](#uilinearrow), [UiNumberField](#uinumberfield), [UiPlot](#uiplot), [UiPlotKind](#uiplotkind), [UiPopup](#uipopup), [UiPopupKind](#uipopupkind), [UiRect](#uirect), [UiScroll](#uiscroll), [UiSlider](#uislider), [UiSplitter](#uisplitter), [UiTable](#uitable), [UiTableRow](#uitablerow), [UiText](#uitext), [UiTextAlign](#uitextalign), [UiTextArea](#uitextarea), [UiTextLineMark](#uitextlinemark), [UiTextSpan](#uitextspan), [UiTextVerticalAlign](#uitextverticalalign), [UiToggle](#uitoggle), [UiTooltip](#uitooltip), [UiTouchButton](#uitouchbutton), [UiTouchStick](#uitouchstick), [UiVirtualList](#uivirtuallist), [Uuid](#uuid), [Vec2](#vec2), [Vec3](#vec3), [Vec4](#vec4), [VolumetricFog](#volumetricfog), [Wait](#wait), [WaitAwaiter](#waitawaiter), [WasNamedAttribute](#wasnamedattribute), [WindowMode](#windowmode), [YSort](#ysort)

## AngleAttribute

`class AngleAttribute : Attribute` in `Devex`

A float field shown in degrees, whose value is in radians.

| Member | Description |
| --- | --- |
| `new AngleAttribute()` |  |

## Animation

`static class Animation` in `Devex`

The animations of the game: the clips the Animator components play on the bones of their entity.

| Member | Description |
| --- | --- |
| `static AnimationEvent[] Events { get; }` | The events the animations played past this frame, in the order they came: those of the clips of Animators, set in the import settings of their model, of the frames of SpriteAnimators, set in their .dvxframes, and of the event tracks of AnimationPlayers. They also reach the OnAnimationEvent of the components of the entity. |
| `static AnimationEvent[] Finished { get; }` | The animations of AnimationPlayers that came to their end this frame, with the entity of their player. They also reach the OnAnimationFinished of its components. |
| `static bool GetBool(Entity entity, string parameter)` |  |
| `static float GetFloat(Entity entity, string parameter)` | A parameter of the state machine; bools and triggers read as 0 or 1. |
| `static int GetInteger(Entity entity, string parameter)` |  |
| `static float GetLayerWeight(Entity entity, string layer)` | The weight code or the controller gives a layer; 0 for a layer neither knows. |
| `static string GetState(Entity entity)` | The state the state machine of the entity is in; empty without a controller. |
| `static string GetState(Entity entity, string layer)` | The state a layer of the state machine is in; empty without that layer. |
| `static float GetStateTime(Entity entity)` | How far into its state the state machine is: 1 at its end, more for a state that loops. |
| `static float GetStateTime(Entity entity, string layer)` | How far into its state a layer of the state machine is. |
| `static float GetTime(Entity entity)` | Seconds into the clip that plays. |
| `static bool IsInState(Entity entity, string state)` | Whether the state machine of the entity is in a state. |
| `static bool IsInState(Entity entity, string state, string layer)` | Whether a layer of the state machine of the entity is in a state. |
| `static bool IsPlaying(Entity entity)` |  |
| `static void Pause(Entity entity)` |  |
| `static void Play(Entity entity)` | Plays the clip the Animator already holds, from its start. |
| `static void Play(Entity entity, AssetId clip, float fade = -1f)` | Plays a clip on the animator of the entity, crossfading over fade seconds; a negative fade takes the blend time of the Animator. The clip becomes the one the Animator holds. |
| `static void ResetTrigger(Entity entity, string parameter)` |  |
| `static void Resume(Entity entity)` | Goes on from where Pause stopped. |
| `static void SetBool(Entity entity, string parameter, bool value)` |  |
| `static void SetFloat(Entity entity, string parameter, float value)` | Sets a float parameter of the state machine of the Animator of the entity. |
| `static void SetInteger(Entity entity, string parameter, int value)` |  |
| `static void SetLayerWeight(Entity entity, string layer, float weight)` | Sets how much of the pose of a layer of the state machine shows, from 0 to 1, in place of the weight its controller gives it: an arm that aims only while the character holds a weapon. The weight parameter of the layer, when it names one, still multiplies it. |
| `static void SetTime(Entity entity, float seconds)` | Jumps to a time of the clip and poses the bones there. |
| `static void SetTrigger(Entity entity, string parameter)` | Sets a trigger, which the transition it lets through resets. |
| `static void Stop(Entity entity)` |  |

## AnimationEvent

`struct AnimationEvent : IEquatable<AnimationEvent>` in `Devex`

An event an animation played past: the entity of its Animator, SpriteAnimator or AnimationPlayer, and the name the animation gives it.

| Member | Description |
| --- | --- |
| `new AnimationEvent(Entity Entity, string Name)` |  |
| `Entity Entity { get; init; }` |  |
| `string Name { get; init; }` |  |

## AnimationPlayer

`ref struct AnimationPlayer : IComponentView<AnimationPlayer>` in `Devex`

The AnimationPlayer component of an entity, read and written in place: `entity.Get<AnimationPlayer>()`.

| Member | Description |
| --- | --- |
| `string Autoplay { get; set; }` | The autoplay field. |
| `ref float BlendTime { get; }` | The blend_time field. |
| `string Current { get; set; }` | The current field. |
| `ref bool Ended { get; }` | The ended field. |
| `ref float Fade { get; }` | The fade field. |
| `ref AssetId Library { get; }` | The library field. |
| `ref bool Moved { get; }` | The moved field. |
| `ref float PlaySpeed { get; }` | The play_speed field. |
| `ref bool Playing { get; }` | The playing field. |
| `ref uint Plays { get; }` | The plays field. |
| `NativeStringList Queue { get; }` | The queue field. |
| `Entity Root { get; set; }` | The root field. |
| `ref float Speed { get; }` | The speed field. |
| `ref float Time { get; }` | The time field. |

## AnimationPlayers

`static class AnimationPlayers` in `Devex`

The AnimationPlayer components, which play the animations of a .dvxanims file on the fields of the entities under them: a door that opens, a menu that slides in, a cutscene.

| Member | Description |
| --- | --- |
| `static void Enqueue(this AnimationPlayer player, string animation)` | Plays an animation once the one that plays ends, after those that wait already; at once when none plays. |
| `static void Pause(this AnimationPlayer player)` | Holds the animation where it is: Play goes on from there. |
| `static void Play(this AnimationPlayer player)` | Plays the animation the player holds: goes on from a pause, or starts over. |
| `static void Play(this AnimationPlayer player, string animation, float fade = -1f, float speed = 1f)` | Plays an animation by name from its start, or from its end at a negative speed, fading from where things are over fade seconds; a negative fade takes the blend time of the player. The one that plays already goes on, and one that was paused goes on from where it was, so that this can be called every frame. What waited is forgotten. |
| `static void PlayBackwards(this AnimationPlayer player, string animation, float fade = -1f)` | Plays an animation from its end to its start: the door that opened closes. |
| `static void Seek(this AnimationPlayer player, float seconds)` | Moves the player to a time of its animation in seconds, without passing the events on the way. Things go there even when it does not play. |
| `static void Stop(this AnimationPlayer player)` | Stops, leaving things where they are, and forgets what waits: Play starts over. |

## Animator

`ref struct Animator : IComponentView<Animator>` in `Devex`

The Animator component of an entity, read and written in place: `entity.Get<Animator>()`.

| Member | Description |
| --- | --- |
| `ref bool ApplyRootMotion { get; }` | The apply_root_motion field. |
| `ref float BlendTime { get; }` | The blend_time field. |
| `ref AssetId Clip { get; }` | The clip field. |
| `ref AssetId Controller { get; }` | The controller field. |
| `ref float LodDistance { get; }` | The lod_distance field. |
| `ref float LodFarDistance { get; }` | The lod_far_distance field. |
| `ref float LodFarFrameRate { get; }` | The lod_far_frame_rate field. |
| `ref float LodFrameRate { get; }` | The lod_frame_rate field. |
| `ref bool Loop { get; }` | The loop field. |
| `ref bool PlayOnStart { get; }` | The play_on_start field. |
| `ref float Speed { get; }` | The speed field. |

## AssetId

`struct AssetId : IEquatable<AssetId>` in `Devex`

Refers to an asset of the project, such as a mesh, a prefab or a scene.

| Member | Description |
| --- | --- |
| `new AssetId(Uuid uuid)` |  |
| `bool Equals(AssetId other)` |  |
| `override bool Equals(object other)` |  |
| `override int GetHashCode()` |  |
| `bool IsValid { get; }` |  |
| `override string ToString()` |  |
| `Uuid Uuid { get; }` |  |
| `static bool op_Equality(AssetId left, AssetId right)` |  |
| `static bool op_Inequality(AssetId left, AssetId right)` |  |

## AssetTypeAttribute

`class AssetTypeAttribute : Attribute` in `Devex`

An AssetId field limited to one kind of asset: "mesh", "material", "texture", "model", "scene", "audio" or "animation".

| Member | Description |
| --- | --- |
| `new AssetTypeAttribute(string type)` |  |
| `string Type { get; }` |  |

## Assets

`static class Assets` in `Devex`

The assets of the game, which fields refer to by AssetId.

| Member | Description |
| --- | --- |
| `static AssetId? Find(string path)` | The asset of a source file, such as "res://assets/prefabs/crate.dvxscene"; null when there is none. An exported game only has the assets its scenes need and those of the folders the project always exports: assets found by path belong in those folders, or in a field of a component. |
| `static bool IsReady(AssetId asset)` | Whether the asset is loaded and, for what is drawn, on the GPU. |
| `static string NameOf(AssetId asset)` | The name of the asset, as FileSystem shows it; null for an asset the game does not have. |
| `static void Preload(AssetId asset)` | Starts loading an asset without using it, so that it is ready when it is shown: meshes, textures and materials load in the background. |
| `static string TypeOf(AssetId asset)` | The type of the asset: "mesh", "texture", "material", "scene", "audio"...; null for none. |

## Atmosphere

`ref struct Atmosphere : IComponentView<Atmosphere>` in `Devex`

The Atmosphere component of an entity, read and written in place: `entity.Get<Atmosphere>()`.

| Member | Description |
| --- | --- |
| `ref float AerialPerspective { get; }` | The aerial_perspective field. |
| `ref Vec3 GroundAlbedo { get; }` | The ground_albedo field. |
| `ref float Height { get; }` | The height field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref float MieAbsorption { get; }` | The mie_absorption field. |
| `ref float MieAnisotropy { get; }` | The mie_anisotropy field. |
| `ref float MieHeight { get; }` | The mie_height field. |
| `ref float MieScattering { get; }` | The mie_scattering field. |
| `ref Vec3 OzoneAbsorption { get; }` | The ozone_absorption field. |
| `ref float PlanetRadius { get; }` | The planet_radius field. |
| `ref float RayleighHeight { get; }` | The rayleigh_height field. |
| `ref Vec3 RayleighScattering { get; }` | The rayleigh_scattering field. |
| `ref float SunDiskIntensity { get; }` | The sun_disk_intensity field. |
| `ref float SunDiskSize { get; }` | The sun_disk_size field. |

## Audio

`static class Audio` in `Devex`

The sounds of the game: those of the AudioSource components of entities, sounds played once, and the volumes of the audio groups of the project.

| Member | Description |
| --- | --- |
| `const string Master = "Master"` | The name of the volume of every group together. |
| `static double ClipLength(AssetId clip)` | The length of a clip in seconds; 0 for a clip that cannot be loaded. |
| `static float GetGroupVolume(string group)` | The volume of an audio group of the project, or of all of them with `Audio.Master`. |
| `static bool IsBusEffectEnabled(string bus, int effect)` | Whether an effect of an audio bus, or of `Audio.Master`, by its place in the chain, changes the sounds. |
| `static bool IsBusMuted(string bus)` | Whether an audio bus of the project is silenced, as Godot's AudioServer.IsBusMute. |
| `static bool IsPlaying(Entity entity)` |  |
| `static void Pause(Entity entity)` |  |
| `static void Play(Entity entity)` | Plays the clip of the AudioSource of the entity from its start. |
| `static void PlayOneShot(AssetId clip, Vec3 position, float volume = 1f, uint group = 0)` | Plays a clip once at a position of the world, in an audio group. |
| `static void PlayOneShot(AssetId clip, float volume = 1f, uint group = 0)` | Plays a clip once, everywhere at the same volume, as music or the sounds of an interface. |
| `static void Resume(Entity entity)` | Goes on from where Pause stopped. |
| `static void SetBusEffectEnabled(string bus, int effect, bool enabled)` | Turns an effect of an audio bus on or off until the game ends, as a muffled sound under water: off, the sounds go through it as they are. |
| `static void SetBusMuted(string bus, bool muted)` | Silences an audio bus, and what sends its sounds to it, or lets it be heard again, until the game ends. |
| `static void SetGroupVolume(string group, float volume)` | Changes the volume of an audio group until the game ends, as a settings menu does: 1 leaves the sounds as they are, 0 silences them. |
| `static void Stop(Entity entity)` |  |

## AudioGroupAttribute

`class AudioGroupAttribute : Attribute` in `Devex`

A uint field that chooses one of the audio groups of the project.

| Member | Description |
| --- | --- |
| `new AudioGroupAttribute()` |  |

## AudioListener

`ref struct AudioListener : IComponentView<AudioListener>` in `Devex`

The AudioListener component of an entity, read and written in place: `entity.Get<AudioListener>()`.

## AudioSource

`ref struct AudioSource : IComponentView<AudioSource>` in `Devex`

The AudioSource component of an entity, read and written in place: `entity.Get<AudioSource>()`.

| Member | Description |
| --- | --- |
| `ref AudioSourceAttenuation Attenuation { get; }` | The attenuation field. |
| `ref AssetId Clip { get; }` | The clip field. |
| `ref float Doppler { get; }` | The doppler field. |
| `ref uint Group { get; }` | The group field. |
| `ref bool Loop { get; }` | The loop field. |
| `ref float MaxDistance { get; }` | The max_distance field. |
| `ref float MinDistance { get; }` | The min_distance field. |
| `ref float Pitch { get; }` | The pitch field. |
| `ref bool PlayOnStart { get; }` | The play_on_start field. |
| `ref float Rolloff { get; }` | The rolloff field. |
| `ref bool Spatial { get; }` | The spatial field. |
| `ref float Volume { get; }` | The volume field. |

## AudioSourceAttenuation

`enum AudioSourceAttenuation` in `Devex`

The values of AudioSource.attenuation.

| Value | Description |
| --- | --- |
| `Inverse` |  |
| `Linear` |  |
| `Exponential` |  |
| `None` |  |

## BlendShapes

`static class BlendShapes` in `Devex`

The blend shapes of the mesh an object shows, the morph targets of its model: a smile, a closed eye. 0 is the mesh as it was made, 1 the whole shape. The clips of the model move them, as do the tracks of an AnimationPlayer and tweens, by "SkinnedMeshRenderer.blend_shapes/smile".

| Member | Description |
| --- | --- |
| `static float GetBlendShape(this Entity entity, string name)` | The weight the entity gives the shape; 0 for one it gives none, which shows as its model has it. |
| `static void SetBlendShape(this Entity entity, string name, float weight)` | Shows as much of a shape of the mesh of the entity. |

## BoxCollider

`ref struct BoxCollider : IComponentView<BoxCollider>` in `Devex`

The BoxCollider component of an entity, read and written in place: `entity.Get<BoxCollider>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Center { get; }` | The center field. |
| `ref Vec3 Size { get; }` | The size field. |
| `ref bool Trigger { get; }` | The trigger field. |

## BoxCollider2D

`ref struct BoxCollider2D : IComponentView<BoxCollider2D>` in `Devex`

The BoxCollider2D component of an entity, read and written in place: `entity.Get<BoxCollider2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec2 Center { get; }` | The center field. |
| `ref bool OneWay { get; }` | The one_way field. |
| `ref Vec2 Size { get; }` | The size field. |
| `ref bool Trigger { get; }` | The trigger field. |

## Camera

`ref struct Camera : IComponentView<Camera>` in `Devex`

The Camera component of an entity, read and written in place: `entity.Get<Camera>()`.

| Member | Description |
| --- | --- |
| `ref float AdaptationSpeed { get; }` | The adaptation_speed field. |
| `ref float AmbientOcclusion { get; }` | The ambient_occlusion field. |
| `ref float AmbientOcclusionRadius { get; }` | The ambient_occlusion_radius field. |
| `ref CameraAntialiasing Antialiasing { get; }` | The antialiasing field. |
| `ref float Aperture { get; }` | The aperture field. |
| `ref bool AutoExposure { get; }` | The auto_exposure field. |
| `ref bool AutoFocus { get; }` | The auto_focus field. |
| `ref float Bloom { get; }` | The bloom field. |
| `ref float BloomThreshold { get; }` | The bloom_threshold field. |
| `ref float ChromaticAberration { get; }` | The chromatic_aberration field. |
| `ref Vec3 ColorFilter { get; }` | The color_filter field. |
| `ref AssetId ColorTable { get; }` | The color_table field. |
| `ref float Contrast { get; }` | The contrast field. |
| `ref bool DepthOfField { get; }` | The depth_of_field field. |
| `ref float Ev100 { get; }` | The ev100 field. |
| `ref float ExposureCompensation { get; }` | The exposure_compensation field. |
| `ref float FarPlane { get; }` | The far_plane field. |
| `ref float FocusDistance { get; }` | The focus_distance field. |
| `ref float Grain { get; }` | The grain field. |
| `ref float MaxEv100 { get; }` | The max_ev100 field. |
| `ref float MinEv100 { get; }` | The min_ev100 field. |
| `ref float MotionBlur { get; }` | The motion_blur field. |
| `ref float NearPlane { get; }` | The near_plane field. |
| `ref float OrthographicSize { get; }` | The orthographic_size field. |
| `ref bool Primary { get; }` | The primary field. |
| `ref CameraProjection Projection { get; }` | The projection field. |
| `ref float Saturation { get; }` | The saturation field. |
| `ref float ScreenReflectionDepthTolerance { get; }` | The screen_reflection_depth_tolerance field. |
| `ref float ScreenReflectionFadeIn { get; }` | The screen_reflection_fade_in field. |
| `ref float ScreenReflectionFadeOut { get; }` | The screen_reflection_fade_out field. |
| `ref int ScreenReflectionSteps { get; }` | The screen_reflection_steps field. |
| `ref float ScreenReflections { get; }` | The screen_reflections field. |
| `ref float Temperature { get; }` | The temperature field. |
| `ref float Tint { get; }` | The tint field. |
| `ref CameraTonemapper Tonemapper { get; }` | The tonemapper field. |
| `ref float VerticalFov { get; }` | The vertical_fov field. |
| `ref float Vignette { get; }` | The vignette field. |

## Camera2D

`ref struct Camera2D : IComponentView<Camera2D>` in `Devex`

The Camera2D component of an entity, read and written in place: `entity.Get<Camera2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec2 Center { get; }` | The center field. |
| `ref float DragBottom { get; }` | The drag_bottom field. |
| `ref bool DragHorizontal { get; }` | The drag_horizontal field. |
| `ref float DragLeft { get; }` | The drag_left field. |
| `ref float DragRight { get; }` | The drag_right field. |
| `ref float DragTop { get; }` | The drag_top field. |
| `ref bool DragVertical { get; }` | The drag_vertical field. |
| `ref bool Enabled { get; }` | The enabled field. |
| `ref bool IgnoreRotation { get; }` | The ignore_rotation field. |
| `ref float LimitBottom { get; }` | The limit_bottom field. |
| `ref float LimitLeft { get; }` | The limit_left field. |
| `ref float LimitRight { get; }` | The limit_right field. |
| `ref bool LimitSmoothed { get; }` | The limit_smoothed field. |
| `ref float LimitTop { get; }` | The limit_top field. |
| `ref bool Limited { get; }` | The limited field. |
| `ref Vec2 Offset { get; }` | The offset field. |
| `ref bool PositionSmoothing { get; }` | The position_smoothing field. |
| `ref float PositionSpeed { get; }` | The position_speed field. |
| `ref bool RotationSmoothing { get; }` | The rotation_smoothing field. |
| `ref float RotationSpeed { get; }` | The rotation_speed field. |
| `ref bool Settled { get; }` | The settled field. |
| `ref float Shake { get; }` | The shake field. |
| `ref float ShakeAngle { get; }` | The shake_angle field. |
| `ref float ShakeDecay { get; }` | The shake_decay field. |
| `ref Vec2 ShakeDistance { get; }` | The shake_distance field. |
| `ref float ShakeFrequency { get; }` | The shake_frequency field. |
| `Entity Target { get; set; }` | The target field. |

## CameraAntialiasing

`enum CameraAntialiasing` in `Devex`

The values of Camera.antialiasing.

| Value | Description |
| --- | --- |
| `None` |  |
| `Temporal` |  |
| `Project` |  |

## CameraProjection

`enum CameraProjection` in `Devex`

The values of Camera.projection.

| Value | Description |
| --- | --- |
| `Perspective` |  |
| `Orthographic` |  |

## CameraTonemapper

`enum CameraTonemapper` in `Devex`

The values of Camera.tonemapper.

| Value | Description |
| --- | --- |
| `Agx` |  |
| `PbrNeutral` |  |
| `Aces` |  |
| `None` |  |

## Cameras

`static class Cameras` in `Devex`

The camera the game is drawn from: where what it shows is in the world, and what its Camera2D component does beyond following. The places are those of the last frame shown, with its smoothing, its limits and its shake.

| Member | Description |
| --- | --- |
| `static bool Jump(Entity camera)` | Makes a Camera2D show its target at once rather than catch up with it: after a door, or a hero brought back to the start. False when the entity has none. |
| `static Entity Primary { get; }` | The first camera of the scene that is Primary, which the game is drawn from; None without one. |
| `static Vec3 ScreenToWorld(Vec2 point, float z = 0f)` | The point of the world under a point of the screen, such as `Input.MousePosition`, on the plane at that Z: the plane of a 2D game by default. The place of the camera when it does not look at that plane. |
| `static bool Shake(Entity camera, float strength)` | Shakes a camera that has a Camera2D; false when it has none. |
| `static bool Shake(float strength)` | Shakes the camera the game is drawn from, from 0 to 1, over the shake already under way: a footstep 0.2, a hit 0.5, an explosion 1. How far and for how long is up to its Camera2D. False when it has none. |
| `static bool WorldToScreen(Vec3 point, out Vec2 screen)` | Where a point of the world shows on the screen, as `Input.MousePosition` counts; false behind the camera. |

## Canvas

`ref struct Canvas : IComponentView<Canvas>` in `Devex`

The Canvas component of an entity, read and written in place: `entity.Get<Canvas>()`.

| Member | Description |
| --- | --- |
| `ref bool Interactive { get; }` | The interactive field. |
| `ref float MatchWidthOrHeight { get; }` | The match_width_or_height field. |
| `ref Vec2 ReferenceResolution { get; }` | The reference_resolution field. |
| `ref CanvasScaleMode ScaleMode { get; }` | The scale_mode field. |
| `ref int SortOrder { get; }` | The sort_order field. |
| `ref AssetId Theme { get; }` | The theme field. |
| `ref bool Visible { get; }` | The visible field. |

## CanvasModulate

`ref struct CanvasModulate : IComponentView<CanvasModulate>` in `Devex`

The CanvasModulate component of an entity, read and written in place: `entity.Get<CanvasModulate>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Color { get; }` | The color field. |

## CanvasScaleMode

`enum CanvasScaleMode` in `Devex`

The values of Canvas.scale_mode.

| Value | Description |
| --- | --- |
| `ConstantPixels` |  |
| `ScaleWithScreen` |  |

## CapsuleCollider

`ref struct CapsuleCollider : IComponentView<CapsuleCollider>` in `Devex`

The CapsuleCollider component of an entity, read and written in place: `entity.Get<CapsuleCollider>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Center { get; }` | The center field. |
| `ref float Height { get; }` | The height field. |
| `ref float Radius { get; }` | The radius field. |
| `ref bool Trigger { get; }` | The trigger field. |

## CapsuleCollider2D

`ref struct CapsuleCollider2D : IComponentView<CapsuleCollider2D>` in `Devex`

The CapsuleCollider2D component of an entity, read and written in place: `entity.Get<CapsuleCollider2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec2 Center { get; }` | The center field. |
| `ref float Height { get; }` | The height field. |
| `ref float Radius { get; }` | The radius field. |
| `ref bool Trigger { get; }` | The trigger field. |

## ChainIk

`ref struct ChainIk : IComponentView<ChainIk>` in `Devex`

The ChainIk component of an entity, read and written in place: `entity.Get<ChainIk>()`.

| Member | Description |
| --- | --- |
| `ref int Bones { get; }` | The bones field. |
| `ref int Iterations { get; }` | The iterations field. |
| `ref int Order { get; }` | The order field. |
| `Entity Target { get; set; }` | The target field. |
| `Entity Tip { get; set; }` | The tip field. |
| `ref float TipRotation { get; }` | The tip_rotation field. |
| `ref float Tolerance { get; }` | The tolerance field. |
| `ref float Weight { get; }` | The weight field. |

## CharacterController

`ref struct CharacterController : IComponentView<CharacterController>` in `Devex`

The CharacterController component of an entity, read and written in place: `entity.Get<CharacterController>()`.

| Member | Description |
| --- | --- |
| `ref float GravityScale { get; }` | The gravity_scale field. |
| `ref bool Grounded { get; }` | The grounded field. |
| `ref float Height { get; }` | The height field. |
| `ref uint Layer { get; }` | The layer field. |
| `ref float Mass { get; }` | The mass field. |
| `ref float MaxSlope { get; }` | The max_slope field. |
| `ref float PushForce { get; }` | The push_force field. |
| `ref float Radius { get; }` | The radius field. |
| `ref float StepHeight { get; }` | The step_height field. |
| `ref Vec3 Velocity { get; }` | The velocity field. |

## CharacterController2D

`ref struct CharacterController2D : IComponentView<CharacterController2D>` in `Devex`

The CharacterController2D component of an entity, read and written in place: `entity.Get<CharacterController2D>()`.

| Member | Description |
| --- | --- |
| `ref float GravityScale { get; }` | The gravity_scale field. |
| `ref Vec2 GroundNormal { get; }` | The ground_normal field. |
| `ref bool Grounded { get; }` | The grounded field. |
| `ref float Height { get; }` | The height field. |
| `ref uint Layer { get; }` | The layer field. |
| `ref float MaxSlope { get; }` | The max_slope field. |
| `ref float PushForce { get; }` | The push_force field. |
| `ref float Radius { get; }` | The radius field. |
| `ref float StepHeight { get; }` | The step_height field. |
| `ref Vec2 Velocity { get; }` | The velocity field. |

## CircleCollider2D

`ref struct CircleCollider2D : IComponentView<CircleCollider2D>` in `Devex`

The CircleCollider2D component of an entity, read and written in place: `entity.Get<CircleCollider2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec2 Center { get; }` | The center field. |
| `ref float Radius { get; }` | The radius field. |
| `ref bool Trigger { get; }` | The trigger field. |

## ColorAttribute

`class ColorAttribute : Attribute` in `Devex`

A Vec3 or Vec4 field holding a linear color, edited with a color picker.

| Member | Description |
| --- | --- |
| `new ColorAttribute()` |  |

## Component

`abstract class Component` in `Devex`

A component of an entity, written in C#: its public fields are saved in scenes and edited in the inspector, and Start, Update, FixedUpdate and LateUpdate run for every entity that has it. Its other fields last as long as the component, reloads of the code included.

| Member | Description |
| --- | --- |
| `new Component()` |  |
| `void DestroyEntity()` | Destroys the entity and its children. |
| `Entity Entity { get; }` | The entity this component belongs to. |
| `virtual void FixedUpdate(float delta)` | Called at the fixed update rate, before each physics step. |
| `bool IsAuthority { get; }` | Whether this game decides for the entity: see `Multiplayer.SetAuthority`. |
| `virtual void LateUpdate(float delta)` | Called once per played frame, after animation and physics interpolation. Use this for camera follow: WorldPosition and WorldMatrix describe the poses displayed this frame. Change the local Transform of cameras and other visuals here; move physics bodies in Update or FixedUpdate. |
| `virtual void OnAnimationEvent(string name)` | Called, before LateUpdate, when an animation of the entity, played by its Animator, its SpriteAnimator or its AnimationPlayer, came to an event: a step, a blow that lands. The bones already stand where the frame shows them. |
| `virtual void OnAnimationFinished(string animation)` | Called, before LateUpdate, when an animation of the AnimationPlayer of the entity came to its end. One that loops never does, nor one that is stopped. |
| `virtual void OnCollisionEnter(Entity other)` | Called, before Update, when the body of the entity started touching another one. |
| `virtual void OnCollisionExit(Entity other)` | Called, before Update, when the body of the entity stopped touching another one. |
| `virtual void OnJointBreak(Entity joint)` | Called, before Update, when a joint broke past its force or torque: on the entity of the joint, and on the bodies it tied. |
| `virtual void OnTriggerEnter(Entity other)` | Called, before Update, when another body entered a trigger of the entity, or the entity entered a trigger. |
| `virtual void OnTriggerExit(Entity other)` | Called, before Update, when another body left a trigger of the entity, or the entity left a trigger. |
| `void Rpc(string method, params object[] arguments)` | Calls a method of this component that says `RpcAttribute`, on the same entity of every other player's game: `Rpc(nameof(Hit), 25)`. A call that its method does not allow, or that does not match its parameters, is not sent, with the reason in the log. |
| `void RpcId(uint peer, string method, params object[] arguments)` | As `Component.Rpc`, on the game of one player. |
| `Scene Scene { get; }` | The scene the entity lives in. |
| `virtual void Start()` | Called once, before the first update of the component. |
| `ref Transform Transform { get; }` | The Transform of the entity, changed in place. |
| `virtual void Update(float delta)` | Called once per frame with the seconds since the previous frame. |

## Contact

`struct Contact` in `Devex`

Two bodies that started or stopped touching during the frame.

| Member | Description |
| --- | --- |
| `readonly Entity First` |  |
| `bool Involves(Entity entity)` |  |
| `Entity Other(Entity entity)` | The entity touching the given one. |
| `readonly ContactPhase Phase` |  |
| `readonly Entity Second` |  |
| `readonly bool Trigger` | At least one of the bodies is a trigger: nothing was blocked, something entered or left. |

## ContactPhase

`enum ContactPhase` in `Devex`

Whether two bodies started or stopped touching.

| Value | Description |
| --- | --- |
| `Begin` |  |
| `End` |  |

## Coroutine

`class Coroutine` in `Devex`

A coroutine: an async method that waits for time, frames, conditions or tweens in the middle of what it does, and goes on during the Update of the frame its wait ends in. public override void Start() => Blink(); async Coroutine Blink() { while (true) { await Wait.Seconds(0.5f); await Tween.Fade(Entity, 0.0f, 0.2f); await Tween.Fade(Entity, 1.0f, 0.2f); } } Calling it starts it. One started by a component, or by a coroutine of the component, ends with the component; the others end with the scene. All of them end when the scene is replaced, the game stops or the code reloads, without running their finally blocks.

| Member | Description |
| --- | --- |
| `CoroutineAwaiter GetAwaiter()` | Awaiting a coroutine waits for its end, and throws what it failed with. |
| `bool IsDone { get; }` | It reached its end, failed, or was stopped. |
| `bool IsStopped { get; }` | It was stopped, or ended with its component or the scene, before its end. |
| `void Stop()` | Ends it where it waits. Coroutines that await it go on. |

## CoroutineAwaiter

`struct CoroutineAwaiter : ICriticalNotifyCompletion, INotifyCompletion` in `Devex`

What awaiting a coroutine gives.

| Member | Description |
| --- | --- |
| `void GetResult()` |  |
| `bool IsCompleted { get; }` |  |
| `void OnCompleted(Action continuation)` |  |
| `void UnsafeOnCompleted(Action continuation)` |  |

## CsgBox

`ref struct CsgBox : IComponentView<CsgBox>` in `Devex`

The CsgBox component of an entity, read and written in place: `entity.Get<CsgBox>()`.

| Member | Description |
| --- | --- |
| `ref bool Collision { get; }` | The collision field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref CsgBoxOperation Operation { get; }` | The operation field. |
| `ref Vec3 Size { get; }` | The size field. |

## CsgBoxOperation

`enum CsgBoxOperation` in `Devex`

The values of CsgBox.operation.

| Value | Description |
| --- | --- |
| `Union` |  |
| `Subtract` |  |
| `Intersect` |  |

## CsgCombiner

`ref struct CsgCombiner : IComponentView<CsgCombiner>` in `Devex`

The CsgCombiner component of an entity, read and written in place: `entity.Get<CsgCombiner>()`.

| Member | Description |
| --- | --- |
| `ref bool Collision { get; }` | The collision field. |
| `ref CsgCombinerOperation Operation { get; }` | The operation field. |

## CsgCombinerOperation

`enum CsgCombinerOperation` in `Devex`

The values of CsgCombiner.operation.

| Value | Description |
| --- | --- |
| `Union` |  |
| `Subtract` |  |
| `Intersect` |  |

## CsgCylinder

`ref struct CsgCylinder : IComponentView<CsgCylinder>` in `Devex`

The CsgCylinder component of an entity, read and written in place: `entity.Get<CsgCylinder>()`.

| Member | Description |
| --- | --- |
| `ref bool Collision { get; }` | The collision field. |
| `ref float Height { get; }` | The height field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref CsgCylinderOperation Operation { get; }` | The operation field. |
| `ref float Radius { get; }` | The radius field. |
| `ref uint Sides { get; }` | The sides field. |

## CsgCylinderOperation

`enum CsgCylinderOperation` in `Devex`

The values of CsgCylinder.operation.

| Value | Description |
| --- | --- |
| `Union` |  |
| `Subtract` |  |
| `Intersect` |  |

## CsgPath

`ref struct CsgPath : IComponentView<CsgPath>` in `Devex`

The CsgPath component of an entity, read and written in place: `entity.Get<CsgPath>()`.

| Member | Description |
| --- | --- |
| `ref bool Collision { get; }` | The collision field. |
| `ref float Depth { get; }` | The depth field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref CsgPathOperation Operation { get; }` | The operation field. |
| `Entity Path { get; set; }` | The path field. |
| `ref float Width { get; }` | The width field. |

## CsgPathOperation

`enum CsgPathOperation` in `Devex`

The values of CsgPath.operation.

| Value | Description |
| --- | --- |
| `Union` |  |
| `Subtract` |  |
| `Intersect` |  |

## CsgSphere

`ref struct CsgSphere : IComponentView<CsgSphere>` in `Devex`

The CsgSphere component of an entity, read and written in place: `entity.Get<CsgSphere>()`.

| Member | Description |
| --- | --- |
| `ref bool Collision { get; }` | The collision field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref CsgSphereOperation Operation { get; }` | The operation field. |
| `ref float Radius { get; }` | The radius field. |
| `ref uint Sides { get; }` | The sides field. |

## CsgSphereOperation

`enum CsgSphereOperation` in `Devex`

The values of CsgSphere.operation.

| Value | Description |
| --- | --- |
| `Union` |  |
| `Subtract` |  |
| `Intersect` |  |

## Curves

`static class Curves` in `Devex`

The curves drawn by hand in the editor, read as tweens read them.

| Member | Description |
| --- | --- |
| `static float Evaluate(AssetId curve, float time)` | The value of the curve at a time; 0 for a curve that cannot be loaded. |

## CylinderCollider

`ref struct CylinderCollider : IComponentView<CylinderCollider>` in `Devex`

The CylinderCollider component of an entity, read and written in place: `entity.Get<CylinderCollider>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Center { get; }` | The center field. |
| `ref float Height { get; }` | The height field. |
| `ref float Radius { get; }` | The radius field. |
| `ref bool Trigger { get; }` | The trigger field. |

## Decal

`ref struct Decal : IComponentView<Decal>` in `Devex`

The Decal component of an entity, read and written in place: `entity.Get<Decal>()`.

| Member | Description |
| --- | --- |
| `ref AssetId Albedo { get; }` | The albedo field. |
| `ref float AlbedoMix { get; }` | The albedo_mix field. |
| `ref bool DistanceFade { get; }` | The distance_fade field. |
| `ref float DistanceFadeBegin { get; }` | The distance_fade_begin field. |
| `ref float DistanceFadeLength { get; }` | The distance_fade_length field. |
| `ref AssetId Emission { get; }` | The emission field. |
| `ref float EmissionEnergy { get; }` | The emission_energy field. |
| `ref float LowerFade { get; }` | The lower_fade field. |
| `ref Vec4 Modulate { get; }` | The modulate field. |
| `ref AssetId Normal { get; }` | The normal field. |
| `ref float NormalFade { get; }` | The normal_fade field. |
| `ref AssetId Orm { get; }` | The orm field. |
| `ref Vec3 Size { get; }` | The size field. |
| `ref float UpperFade { get; }` | The upper_fade field. |

## DirectionalLight

`ref struct DirectionalLight : IComponentView<DirectionalLight>` in `Devex`

The DirectionalLight component of an entity, read and written in place: `entity.Get<DirectionalLight>()`.

| Member | Description |
| --- | --- |
| `ref float AngularSize { get; }` | The angular_size field. |
| `ref bool CastShadows { get; }` | The cast_shadows field. |
| `ref Vec3 Color { get; }` | The color field. |
| `ref bool FollowAtmosphere { get; }` | The follow_atmosphere field. |
| `ref float Illuminance { get; }` | The illuminance field. |
| `ref float ShadowDistance { get; }` | The shadow_distance field. |
| `ref float Temperature { get; }` | The temperature field. |

## DirectionalLight2D

`ref struct DirectionalLight2D : IComponentView<DirectionalLight2D>` in `Devex`

The DirectionalLight2D component of an entity, read and written in place: `entity.Get<DirectionalLight2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Color { get; }` | The color field. |
| `ref float Energy { get; }` | The energy field. |
| `ref float Height { get; }` | The height field. |
| `ref uint ItemMask { get; }` | The item_mask field. |
| `ref float ShadowDistance { get; }` | The shadow_distance field. |
| `ref uint ShadowMask { get; }` | The shadow_mask field. |
| `ref float ShadowSoftness { get; }` | The shadow_softness field. |
| `ref bool Shadows { get; }` | The shadows field. |

## DistanceJoint

`ref struct DistanceJoint : IComponentView<DistanceJoint>` in `Devex`

The DistanceJoint component of an entity, read and written in place: `entity.Get<DistanceJoint>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Anchor { get; }` | The anchor field. |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |
| `ref float Damping { get; }` | The damping field. |
| `ref float Length { get; }` | The length field. |
| `ref bool Rope { get; }` | The rope field. |
| `ref float Spring { get; }` | The spring field. |

## DistanceJoint2D

`ref struct DistanceJoint2D : IComponentView<DistanceJoint2D>` in `Devex`

The DistanceJoint2D component of an entity, read and written in place: `entity.Get<DistanceJoint2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec2 Anchor { get; }` | The anchor field. |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |
| `ref float Damping { get; }` | The damping field. |
| `ref float Length { get; }` | The length field. |
| `ref bool Rope { get; }` | The rope field. |
| `ref float Spring { get; }` | The spring field. |

## Ease

`enum Ease` in `Devex`

How a tween moves between its ends, as the Tweener component's ease names them.

| Value | Description |
| --- | --- |
| `Linear` |  |
| `InQuad` |  |
| `OutQuad` |  |
| `InOutQuad` |  |
| `InCubic` |  |
| `OutCubic` |  |
| `InOutCubic` |  |
| `InSine` |  |
| `OutSine` |  |
| `InOutSine` |  |
| `InExpo` |  |
| `OutExpo` |  |
| `InOutExpo` |  |
| `InBack` |  |
| `OutBack` |  |
| `InOutBack` |  |
| `InElastic` |  |
| `OutElastic` |  |
| `InOutElastic` |  |
| `InBounce` |  |
| `OutBounce` |  |
| `InOutBounce` |  |

## EditorCommandAttribute

`class EditorCommandAttribute : Attribute` in `Devex`

Adds a public static void method taking EditorContext to Editor > Addon Tools. The addon id must match an installed addon with editor tools enabled in Project Settings. Commands run on a copy of the edited scene and commit as one undoable change on success.

| Member | Description |
| --- | --- |
| `new EditorCommandAttribute(string addonId, string name)` |  |
| `string AddonId { get; }` |  |
| `string Name { get; }` |  |

## EditorContext

`class EditorContext` in `Devex`

The edited scene and selection, available only during an editor command.

| Member | Description |
| --- | --- |
| `Entity CreateEntity(string name)` | Creates a root entity with a default Transform, like the editor's Create Entity. |
| `Scene Scene { get; }` |  |
| `IReadOnlyList<Entity> Selection { get; }` |  |

## Entity

`struct Entity : IEquatable<Entity>` in `Devex`

An entity of the scene that plays: the handle the engine uses. It becomes invalid when the entity is destroyed, which IsAlive tells. Its components are reached with Get, Has, Add and Remove: `entity.Get<RigidBody>()` for the components of the engine and of the game's C++ code, `entity.Get<Door>()` for a C# component.

| Member | Description |
| --- | --- |
| `new Entity(uint index, uint generation)` |  |
| `IEnumerable<Entity> Children { get; }` | The children of the entity, in order. |
| `static Entity Create(string name)` | Creates an entity at the root of the scene. |
| `void Destroy()` | Destroys the entity and its descendants. |
| `bool Equals(Entity other)` |  |
| `override bool Equals(object other)` |  |
| `static Entity Find(string name)` | The first entity with this name, depth first; None when there is none. |
| `readonly uint Generation` |  |
| `override int GetHashCode()` |  |
| `bool HasTransform { get; }` |  |
| `readonly uint Index` |  |
| `bool IsAlive { get; }` | Whether the entity still exists in the scene. |
| `bool IsValid { get; }` | Whether the handle names an entity, alive or not. Live entities never have generation 0. |
| `string Name { get; set; }` |  |
| `static Entity None { get; }` | No entity. |
| `Entity Parent { get; }` | The parent of the entity; None for a root. |
| `void SetParent(Entity parent)` | Moves the entity under a new parent, or to the roots with None, keeping its local transform. |
| `override string ToString()` |  |
| `ref Transform Transform { get; }` | The Transform of the entity, changed in place. |
| `Uuid Uuid { get; }` | The UUID of the entity, which scenes and entity fields refer to. |
| `Matrix4x4 WorldMatrix { get; }` | The current world pose, including physics interpolation during LateUpdate. |
| `Vec3 WorldPosition { get; }` | Where the entity is in the world, as of the last update of the transforms. |
| `static bool op_Equality(Entity left, Entity right)` |  |
| `static bool op_Inequality(Entity left, Entity right)` |  |

## Environment

`ref struct Environment : IComponentView<Environment>` in `Devex`

The Environment component of an entity, read and written in place: `entity.Get<Environment>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Color { get; }` | The color field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref float Rotation { get; }` | The rotation field. |
| `ref AssetId Sky { get; }` | The sky field. |
| `ref AssetId SkyMaterial { get; }` | The sky_material field. |

## FixedJoint

`ref struct FixedJoint : IComponentView<FixedJoint>` in `Devex`

The FixedJoint component of an entity, read and written in place: `entity.Get<FixedJoint>()`.

| Member | Description |
| --- | --- |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref float BreakTorque { get; }` | The break_torque field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |

## FixedJoint2D

`ref struct FixedJoint2D : IComponentView<FixedJoint2D>` in `Devex`

The FixedJoint2D component of an entity, read and written in place: `entity.Get<FixedJoint2D>()`.

| Member | Description |
| --- | --- |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref float BreakTorque { get; }` | The break_torque field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |

## Fog

`ref struct Fog : IComponentView<Fog>` in `Devex`

The Fog component of an entity, read and written in place: `entity.Get<Fog>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Color { get; }` | The color field. |
| `ref float Density { get; }` | The density field. |
| `ref float Falloff { get; }` | The falloff field. |
| `ref float Height { get; }` | The height field. |
| `ref float MaxOpacity { get; }` | The max_opacity field. |
| `ref float SkyBlend { get; }` | The sky_blend field. |
| `ref float StartDistance { get; }` | The start_distance field. |
| `ref float SunAnisotropy { get; }` | The sun_anisotropy field. |
| `ref float SunScattering { get; }` | The sun_scattering field. |

## FogVolume

`ref struct FogVolume : IComponentView<FogVolume>` in `Devex`

The FogVolume component of an entity, read and written in place: `entity.Get<FogVolume>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Albedo { get; }` | The albedo field. |
| `ref float Density { get; }` | The density field. |
| `ref float EdgeFade { get; }` | The edge_fade field. |
| `ref Vec3 Emission { get; }` | The emission field. |
| `ref float HeightFalloff { get; }` | The height_falloff field. |
| `ref FogVolumeShape Shape { get; }` | The shape field. |
| `ref Vec3 Size { get; }` | The size field. |

## FogVolumeShape

`enum FogVolumeShape` in `Devex`

The values of FogVolume.shape.

| Value | Description |
| --- | --- |
| `Box` |  |
| `Ellipsoid` |  |
| `World` |  |

## Game

`static class Game` in `Devex`

The game as a whole: quitting it and changing its scene.

| Member | Description |
| --- | --- |
| `static bool IsLoadingScene { get; }` | Whether a scene is loading in the background. |
| `static void LoadScene(AssetId scene)` | Replaces the scene once the updates of the frame are done; the new scene starts over. |
| `static void LoadScene(string path)` | Replaces the scene by its path, such as "res://assets/scenes/arena.dvxscene". |
| `static void LoadSceneInBackground(AssetId scene)` | Loads a scene in the background: what it shows loads while this scene goes on, then it replaces this one. `Game.LoadingProgress` says how far it is, for a loading screen. |
| `static void LoadSceneInBackground(string path)` | Loads a scene in the background by its path. |
| `static float LoadingProgress { get; }` | How much of the scene loading in the background is ready, from 0 to 1; 0 when none is. |
| `static void Quit()` | Ends the game: the player quits, and the editor stops playing. |

## GameSystemAttribute

`class GameSystemAttribute : Attribute` in `Devex`

A static method the engine runs for the whole scene at each phase, after the components of that phase. It takes the scene, or nothing: `static void Spawn(Scene scene)`.

| Member | Description |
| --- | --- |
| `new GameSystemAttribute(SystemPhase phase = Update)` |  |
| `int Order { get; init; }` | Systems run by increasing order, then in the order they were found. |
| `SystemPhase Phase { get; }` |  |

## GlobalIllumination

`ref struct GlobalIllumination : IComponentView<GlobalIllumination>` in `Devex`

The GlobalIllumination component of an entity, read and written in place: `entity.Get<GlobalIllumination>()`.

| Member | Description |
| --- | --- |
| `ref float BounceFeedback { get; }` | The bounce_feedback field. |
| `ref int Cascades { get; }` | The cascades field. |
| `ref float CellSize { get; }` | The cell_size field. |
| `ref float Energy { get; }` | The energy field. |
| `ref float NormalBias { get; }` | The normal_bias field. |
| `ref GlobalIlluminationQuality Quality { get; }` | The quality field. |
| `ref bool ReadSkyLight { get; }` | The read_sky_light field. |

## GlobalIlluminationQuality

`enum GlobalIlluminationQuality` in `Devex`

The values of GlobalIllumination.quality.

| Value | Description |
| --- | --- |
| `Low` |  |
| `Medium` |  |
| `High` |  |

## Globals

`static class Globals` in `Devex`

Named scenes that stay alive across level changes.

| Member | Description |
| --- | --- |
| `static Entity Find(string name)` | The root entity of an enabled autoload, or Entity.None. |

## GridCoordinates

`struct GridCoordinates` in `Devex`

A cell of a GridMap.

| Member | Description |
| --- | --- |
| `new GridCoordinates(int x, int y, int z)` |  |
| `override string ToString()` |  |
| `int X` |  |
| `int Y` |  |
| `int Z` |  |

## GridMap

`ref struct GridMap : IComponentView<GridMap>` in `Devex`

The GridMap component of an entity, read and written in place: `entity.Get<GridMap>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 CellSize { get; }` | The cell_size field. |
| `NativeList<int> Cells { get; }` | The cells field. |
| `ref bool Collision { get; }` | The collision field. |
| `ref AssetId Palette { get; }` | The palette field. |

## Grids

`static class Grids` in `Devex`

What a game does to the GridMap component of an entity while it runs, for a game where the player builds.

| Member | Description |
| --- | --- |
| `static GridCoordinates CellAt(Entity grid, Vec3 position)` | The cell a position of the world is in. |
| `static int PieceAt(Entity grid, GridCoordinates cell)` | The piece in a cell, -1 when it is empty. |
| `static Vec3 PositionOf(Entity grid, GridCoordinates cell)` | Where a piece of a cell stands, in the world: the middle of its cell, at the bottom. |
| `static bool Remove(Entity grid, GridCoordinates cell)` | Empties a cell; false when it was empty. |
| `static void Set(Entity grid, GridCoordinates cell, int piece, int rotation = 0)` | Puts a piece of the palette in a cell, replacing what was there, turned by quarters around Y. |

## GroupAttribute

`class GroupAttribute : Attribute` in `Devex`

Starts a collapsible inspector section. Following fields stay in it until the next Group.

| Member | Description |
| --- | --- |
| `new GroupAttribute(string name)` |  |
| `string Name { get; }` |  |

## HiddenAttribute

`class HiddenAttribute : Attribute` in `Devex`

A public field that is not saved and not shown in the inspector.

| Member | Description |
| --- | --- |
| `new HiddenAttribute()` |  |

## HingeJoint

`ref struct HingeJoint : IComponentView<HingeJoint>` in `Devex`

The HingeJoint component of an entity, read and written in place: `entity.Get<HingeJoint>()`.

| Member | Description |
| --- | --- |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref float BreakTorque { get; }` | The break_torque field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |
| `ref float LowerAngle { get; }` | The lower_angle field. |
| `ref float MaxMotorTorque { get; }` | The max_motor_torque field. |
| `ref float MotorSpeed { get; }` | The motor_speed field. |
| `ref float UpperAngle { get; }` | The upper_angle field. |
| `ref bool UseLimits { get; }` | The use_limits field. |
| `ref bool UseMotor { get; }` | The use_motor field. |

## HingeJoint2D

`ref struct HingeJoint2D : IComponentView<HingeJoint2D>` in `Devex`

The HingeJoint2D component of an entity, read and written in place: `entity.Get<HingeJoint2D>()`.

| Member | Description |
| --- | --- |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref float BreakTorque { get; }` | The break_torque field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |
| `ref float LowerAngle { get; }` | The lower_angle field. |
| `ref float MaxMotorTorque { get; }` | The max_motor_torque field. |
| `ref float MotorSpeed { get; }` | The motor_speed field. |
| `ref float UpperAngle { get; }` | The upper_angle field. |
| `ref bool UseLimits { get; }` | The use_limits field. |
| `ref bool UseMotor { get; }` | The use_motor field. |

## IComponentView&lt;TSelf&gt;

`interface IComponentView<TSelf>` in `Devex`

A view of a component written in C++, generated from its reflection: a ref struct over the component's memory, whose properties read and write its fields in place. It is only valid during the call that got it, until components are added to or removed from the scene.

| Member | Description |
| --- | --- |
| `static TSelf At(void* component)` | The view of the component at this address. |
| `static ulong LayoutHash { get; }` | The fields the view was generated for, their names and kinds, checked against the running engine before any access. Where they are in memory is read from the engine. |
| `static string TypeName { get; }` | The name of the component type in the engine. |

## Input

`static class Input` in `Devex`

Keyboard and mouse of the current frame. "Pressed" is true only on the frame of the press.

| Member | Description |
| --- | --- |
| `static float ActionAxis(string action)` | From -1 to 1 for an axis, 0 or 1 for a button, 0 for a vector. |
| `static Vec2 ActionVector(string action)` | A direction of length 1 at most, with Y up; an axis along X; zero for a button. |
| `static int BindingCount(string action)` | How many bindings the action has, in the order of the project settings. |
| `static string BindingLabel(string action, int binding)` | What to show for a binding: the key as the keyboard prints it, or the name of the button. |
| `static bool IsActionDown(string action)` | A button held down; an axis or a vector pushed at least halfway. |
| `static bool IsContextActive(string context)` |  |
| `static bool IsKeyDown(Key key)` |  |
| `static bool IsListeningForBinding { get; }` | Whether a binding waits for a key. |
| `static bool IsMouseButtonDown(MouseButton button)` |  |
| `static void ListenForBinding(string action, int binding)` | Waits for the next key or button the player presses and binds it to the action, in place of one of its bindings: a keyboard binding takes a key or a mouse button, a gamepad one a gamepad button. Escape gives up. The bindings are saved for the next games. |
| `static bool MouseCaptured { get; set; }` | A captured mouse is hidden and reports unbounded motion, as a first-person camera needs. Off, the cursor shows. |
| `static Vec2 MouseDelta { get; }` | How far the mouse moved since the previous frame, in pixels. |
| `static MouseMode MouseMode { get; set; }` | What the mouse does over the window: the cursor comes back by itself over other windows. |
| `static Vec2 MousePosition { get; }` | Where the mouse is in the window, in pixels, or among the units of the game when its project stretches it to the window (display/window/stretch/mode), as the interface is laid out. |
| `static void ResetBindings()` | Every binding back to those of the project settings. |
| `static void SetContextActive(string context, bool active)` | Turns a context of actions on or off, such as the actions of the game while a menu is open: the actions of a context that is off read as released. Contexts start as the project says, and keep their state from scene to scene. |
| `static void StopListeningForBinding()` |  |
| `static Touch[] Touches { get; }` | The fingers on the screen this frame, in the order they touched it, with those lifted this frame. The first one is also the mouse while the project emulates the mouse from touch. |
| `static bool WasActionPressed(string action)` | During the frame the action went down. Read it from Update rather than FixedUpdate. |
| `static bool WasActionReleased(string action)` | During the frame the action went up. |
| `static bool WasKeyPressed(Key key)` |  |
| `static bool WasMouseButtonPressed(MouseButton button)` |  |

## InstanceShaderParameters

`static class InstanceShaderParameters` in `Devex`

The instance uniforms of the shader an object draws with, as Godot's set_instance_shader_parameter: its renderer (MeshRenderer, SkinnedMeshRenderer, SpriteRenderer, Tilemap) gives them its own values, the flash of one enemy that was hit, and the objects that give none keep the defaults of the shader. Tweens reach them as "SpriteRenderer.instance_shader_parameters/flash".

| Member | Description |
| --- | --- |
| `static Vec4 GetInstanceShaderParameter(this Entity entity, string name)` | The value the object gives the uniform, else the default of its shader. |
| `static void ResetInstanceShaderParameter(this Entity entity, string name)` | Lets the object take the default of the shader again. |
| `static void SetInstanceShaderParameter(this Entity entity, string name, Vec2 value)` |  |
| `static void SetInstanceShaderParameter(this Entity entity, string name, Vec3 value)` |  |
| `static void SetInstanceShaderParameter(this Entity entity, string name, Vec4 value)` |  |
| `static void SetInstanceShaderParameter(this Entity entity, string name, bool value)` |  |
| `static void SetInstanceShaderParameter(this Entity entity, string name, float value)` |  |
| `static void SetInstanceShaderParameter(this Entity entity, string name, int value)` |  |

## JointBreak

`struct JointBreak` in `Devex`

A joint that broke during the frame, and the bodies it tied; BodyB is not valid for the world.

| Member | Description |
| --- | --- |
| `readonly Entity BodyA` |  |
| `readonly Entity BodyB` |  |
| `readonly Entity Joint` |  |

## Key

`enum Key` in `Devex`

A physical key, named after its position on a US QWERTY keyboard: Key.W is the key labelled Z on AZERTY. The values are USB HID keyboard usages, like the engine's.

| Value | Description |
| --- | --- |
| `Unknown` |  |
| `A` |  |
| `B` |  |
| `C` |  |
| `D` |  |
| `E` |  |
| `F` |  |
| `G` |  |
| `H` |  |
| `I` |  |
| `J` |  |
| `K` |  |
| `L` |  |
| `M` |  |
| `N` |  |
| `O` |  |
| `P` |  |
| `Q` |  |
| `R` |  |
| `S` |  |
| `T` |  |
| `U` |  |
| `V` |  |
| `W` |  |
| `X` |  |
| `Y` |  |
| `Z` |  |
| `Digit1` |  |
| `Digit2` |  |
| `Digit3` |  |
| `Digit4` |  |
| `Digit5` |  |
| `Digit6` |  |
| `Digit7` |  |
| `Digit8` |  |
| `Digit9` |  |
| `Digit0` |  |
| `Enter` |  |
| `Escape` |  |
| `Backspace` |  |
| `Tab` |  |
| `Space` |  |
| `Minus` |  |
| `Equals` |  |
| `LeftBracket` |  |
| `RightBracket` |  |
| `Backslash` |  |
| `NonUsHash` |  |
| `Semicolon` |  |
| `Apostrophe` |  |
| `Grave` |  |
| `Comma` |  |
| `Period` |  |
| `Slash` |  |
| `CapsLock` |  |
| `F1` |  |
| `F2` |  |
| `F3` |  |
| `F4` |  |
| `F5` |  |
| `F6` |  |
| `F7` |  |
| `F8` |  |
| `F9` |  |
| `F10` |  |
| `F11` |  |
| `F12` |  |
| `PrintScreen` |  |
| `ScrollLock` |  |
| `Pause` |  |
| `Insert` |  |
| `Home` |  |
| `PageUp` |  |
| `Delete` |  |
| `End` |  |
| `PageDown` |  |
| `Right` |  |
| `Left` |  |
| `Down` |  |
| `Up` |  |
| `NumLock` |  |
| `KeypadDivide` |  |
| `KeypadMultiply` |  |
| `KeypadMinus` |  |
| `KeypadPlus` |  |
| `KeypadEnter` |  |
| `Keypad1` |  |
| `Keypad2` |  |
| `Keypad3` |  |
| `Keypad4` |  |
| `Keypad5` |  |
| `Keypad6` |  |
| `Keypad7` |  |
| `Keypad8` |  |
| `Keypad9` |  |
| `Keypad0` |  |
| `KeypadPeriod` |  |
| `NonUsBackslash` |  |
| `Application` |  |
| `Back` |  |
| `LeftControl` |  |
| `LeftShift` |  |
| `LeftAlt` |  |
| `LeftSuper` |  |
| `RightControl` |  |
| `RightShift` |  |
| `RightAlt` |  |
| `RightSuper` |  |

## LightOccluder2D

`ref struct LightOccluder2D : IComponentView<LightOccluder2D>` in `Devex`

The LightOccluder2D component of an entity, read and written in place: `entity.Get<LightOccluder2D>()`.

| Member | Description |
| --- | --- |
| `ref bool Closed { get; }` | The closed field. |
| `ref uint Mask { get; }` | The mask field. |
| `NativeList<Vec2> Points { get; }` | The points field. |

## LightProbeVolume

`ref struct LightProbeVolume : IComponentView<LightProbeVolume>` in `Devex`

The LightProbeVolume component of an entity, read and written in place: `entity.Get<LightProbeVolume>()`.

| Member | Description |
| --- | --- |
| `ref float BlendDistance { get; }` | The blend_distance field. |
| `ref int Bounces { get; }` | The bounces field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref AssetId Irradiance { get; }` | The irradiance field. |
| `ref Vec3 Size { get; }` | The size field. |
| `ref float Spacing { get; }` | The spacing field. |

## Line2D

`ref struct Line2D : IComponentView<Line2D>` in `Devex`

The Line2D component of an entity, read and written in place: `entity.Get<Line2D>()`.

| Member | Description |
| --- | --- |
| `ref bool Antialiased { get; }` | The antialiased field. |
| `ref Line2DBeginCap BeginCap { get; }` | The begin_cap field. |
| `ref Line2DBlend Blend { get; }` | The blend field. |
| `ref bool Closed { get; }` | The closed field. |
| `ref Vec4 Color { get; }` | The color field. |
| `ref Line2DEndCap EndCap { get; }` | The end_cap field. |
| `NativeList<Vec4> Gradient { get; }` | The gradient field. |
| `NativeStringList InstanceShaderParameters { get; }` | The instance_shader_parameters field. |
| `NativeList<Vec4> InstanceShaderValues { get; }` | The instance_shader_values field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref Line2DJointMode JointMode { get; }` | The joint_mode field. |
| `ref uint LightMask { get; }` | The light_mask field. |
| `ref bool Lit { get; }` | The lit field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref int Order { get; }` | The order field. |
| `NativeList<Vec2> Points { get; }` | The points field. |
| `ref int RoundPrecision { get; }` | The round_precision field. |
| `ref float SharpLimit { get; }` | The sharp_limit field. |
| `string SortingLayer { get; set; }` | The sorting_layer field. |
| `ref AssetId Texture { get; }` | The texture field. |
| `ref Line2DTextureMode TextureMode { get; }` | The texture_mode field. |
| `ref bool Unshaded { get; }` | The unshaded field. |
| `ref float Width { get; }` | The width field. |
| `ref AssetId WidthCurve { get; }` | The width_curve field. |

## Line2DBeginCap

`enum Line2DBeginCap` in `Devex`

The values of Line2D.begin_cap.

| Value | Description |
| --- | --- |
| `None` |  |
| `Box` |  |
| `Round` |  |

## Line2DBlend

`enum Line2DBlend` in `Devex`

The values of Line2D.blend.

| Value | Description |
| --- | --- |
| `Alpha` |  |
| `Additive` |  |
| `Subtract` |  |
| `Multiply` |  |
| `Premultiplied` |  |

## Line2DEndCap

`enum Line2DEndCap` in `Devex`

The values of Line2D.end_cap.

| Value | Description |
| --- | --- |
| `None` |  |
| `Box` |  |
| `Round` |  |

## Line2DJointMode

`enum Line2DJointMode` in `Devex`

The values of Line2D.joint_mode.

| Value | Description |
| --- | --- |
| `Sharp` |  |
| `Bevel` |  |
| `Round` |  |

## Line2DTextureMode

`enum Line2DTextureMode` in `Devex`

The values of Line2D.texture_mode.

| Value | Description |
| --- | --- |
| `Tile` |  |
| `Stretch` |  |

## Localization

`static class Localization` in `Devex`

The translations of the game, from the .csv tables of the project, and the language it shows. The texts of the interface translate themselves; `Localization.Tr` gives the others.

| Member | Description |
| --- | --- |
| `static string FallbackLanguage { get; }` | What shows where the language has no message, as Project Settings set it. |
| `static string Language { get; set; }` | The language shown, a code such as "fr" or "pt_BR". Setting it shows the closest language the tables have, and keeps it as the player's choice for the next launches. |
| `static string LanguageName(string code)` | The name of a language in itself, as a menu of languages shows it: "Français" for "fr". |
| `static string[] Languages { get; }` | The languages the tables have a column for, sorted: what a menu of languages lists. |
| `static string Tr(string key)` | The message of a key in the language shown, or the key itself when no table has one. |
| `static string Tr(string key, params (string, object)[] values)` | The same, with each {name} replaced by its value: `Tr("SCORE", ("points", 12))`. {{ and }} write braces; a name without a value stays as it is written. |

## Log

`static class Log` in `Devex`

The engine's log, which the editor shows in its output panel.

| Member | Description |
| --- | --- |
| `static void Debug(string message)` |  |
| `static void Error(string message)` |  |
| `static void Info(string message)` |  |
| `static void Warning(string message)` |  |

## LookAtIk

`ref struct LookAtIk : IComponentView<LookAtIk>` in `Devex`

The LookAtIk component of an entity, read and written in place: `entity.Get<LookAtIk>()`.

| Member | Description |
| --- | --- |
| `ref LookAtIkAxis Axis { get; }` | The axis field. |
| `Entity Bone { get; set; }` | The bone field. |
| `ref float Limit { get; }` | The limit field. |
| `ref int Order { get; }` | The order field. |
| `ref float Smoothing { get; }` | The smoothing field. |
| `Entity Target { get; set; }` | The target field. |
| `ref Quat Turned { get; }` | The turned field. |
| `ref bool Upright { get; }` | The upright field. |
| `ref float Weight { get; }` | The weight field. |

## LookAtIkAxis

`enum LookAtIkAxis` in `Devex`

The values of LookAtIk.axis.

| Value | Description |
| --- | --- |
| `X` |  |
| `MinusX` |  |
| `Y` |  |
| `MinusY` |  |
| `Z` |  |
| `MinusZ` |  |

## ManagedComponentAccess

`static class ManagedComponentAccess` in `Devex`

The C# components of an entity.

| Member | Description |
| --- | --- |
| `static T Add<T>(this Entity entity)` | Adds the C# component with its default values, or returns the one the entity has. |
| `static T Get<T>(this Entity entity)` | The C# component of the entity, or null when it has none. |
| `static bool Has<T>(this Entity entity)` |  |
| `static void Remove<T>(this Entity entity)` |  |
| `static bool TryGet<T>(this Entity entity, out T component)` | The C# component of the entity, when it has one. |

## Materials

`static class Materials` in `Devex`

The uniforms of the materials drawn by shaders of the project, changed while the game runs, as Godot's set_shader_parameter: every object drawn with the material changes. Its file keeps its values, which come back when the editor stops playing. Instance uniforms are given by each object, with `InstanceShaderParameters`.

| Member | Description |
| --- | --- |
| `static Vec4 GetShaderParameter(AssetId material, string name)` | The value of a uniform of the material, in as many components as it has: the one it was given, else the default of its shader. |
| `static void SetShaderParameter(AssetId material, string name, AssetId texture)` | Gives a texture uniform of the material another texture of the project. |
| `static void SetShaderParameter(AssetId material, string name, Vec2 value)` |  |
| `static void SetShaderParameter(AssetId material, string name, Vec3 value)` |  |
| `static void SetShaderParameter(AssetId material, string name, Vec4 value)` |  |
| `static void SetShaderParameter(AssetId material, string name, bool value)` |  |
| `static void SetShaderParameter(AssetId material, string name, float value)` |  |
| `static void SetShaderParameter(AssetId material, string name, int value)` |  |

## MeshCollider

`ref struct MeshCollider : IComponentView<MeshCollider>` in `Devex`

The MeshCollider component of an entity, read and written in place: `entity.Get<MeshCollider>()`.

| Member | Description |
| --- | --- |
| `ref bool Convex { get; }` | The convex field. |
| `ref AssetId Mesh { get; }` | The mesh field. |
| `ref bool Trigger { get; }` | The trigger field. |

## MeshRenderer

`ref struct MeshRenderer : IComponentView<MeshRenderer>` in `Devex`

The MeshRenderer component of an entity, read and written in place: `entity.Get<MeshRenderer>()`.

| Member | Description |
| --- | --- |
| `NativeStringList BlendShapeNames { get; }` | The blend_shape_names field. |
| `NativeList<float> BlendShapeWeights { get; }` | The blend_shape_weights field. |
| `ref bool CastShadows { get; }` | The cast_shadows field. |
| `ref bool GlobalIllumination { get; }` | The global_illumination field. |
| `NativeStringList InstanceShaderParameters { get; }` | The instance_shader_parameters field. |
| `NativeList<Vec4> InstanceShaderValues { get; }` | The instance_shader_values field. |
| `ref float LodBias { get; }` | The lod_bias field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref AssetId Mesh { get; }` | The mesh field. |

## MeshVertex

`struct MeshVertex` in `Devex`

A vertex of a mesh, as the engine holds it.

| Member | Description |
| --- | --- |
| `Vec3 Normal` |  |
| `Vec3 Position` |  |
| `Vec4 Tangent` | The direction of increasing U; W is the sign of the bitangent. |
| `Vec2 Uv` | Texture coordinates, with the origin at the top-left corner. |

## Meshes

`static class Meshes` in `Devex`

The triangles of meshes, read as mesh colliders and the navigation read them.

| Member | Description |
| --- | --- |
| `static bool Bounds(AssetId mesh, out Vec3 min, out Vec3 max)` | The box around its vertices, in the space of the mesh; false when it cannot be loaded. |
| `static uint[] Indices(AssetId mesh)` | The indices of its triangles, three by three, copied. |
| `static MeshVertex[] Vertices(AssetId mesh)` | The vertices of a mesh, copied; empty when it cannot be loaded. |

## MouseButton

`enum MouseButton` in `Devex`

A mouse button, as the engine numbers them.

| Value | Description |
| --- | --- |
| `Left` |  |
| `Middle` |  |
| `Right` |  |
| `X1` |  |
| `X2` |  |

## MouseMode

`enum MouseMode` in `Devex`

What the mouse does over the window of the game.

| Value | Description |
| --- | --- |
| `Visible` | The cursor shows and goes where it wants. |
| `Hidden` | No cursor over the window, as in a game played with the keyboard. The mouse still moves and clicks. |
| `Captured` | No cursor, and motion without bounds, as a first-person camera needs. |
| `Confined` | The cursor shows and stays inside the window. |
| `ConfinedHidden` | No cursor, and the mouse stays inside the window. |

## Multiplayer

`static class Multiplayer` in `Devex`

The network of the game: a player hosts a session, and the others join it by its address. The host is always player 1. A session ends with the game, or with `Multiplayer.Leave`.

| Member | Description |
| --- | --- |
| `const uint Everyone = 0` | As the destination of a call: every other player of the session. |
| `const uint HostPeer = 1` | The number of the host in every session. |
| `static uint AuthorityOf(Entity entity)` | The player that decides for an entity. |
| `static event Action Connected` | This game joined the session it was joining; `Multiplayer.LocalPeer` is known from now on. |
| `static event Action ConnectionFailed` | The host could not be reached, or refused this game. |
| `static event Action Disconnected` | The session ended for this game: the host left, or stopped answering. |
| `static bool Host(int port, int maxClients = 16)` | Starts a session as its host; false when it cannot be, with the reason in the log. |
| `static bool IsAuthority(Entity entity)` | Whether this game decides for an entity; always, outside a session. |
| `static bool IsHost { get; }` | Whether this game hosts the session. |
| `static bool Join(string address, int port)` | Starts joining a session; false when it cannot start, with the reason in the log. `Multiplayer.Connected` or `Multiplayer.ConnectionFailed` tells how it went. |
| `static void Leave()` | Ends the session for this game, telling the others. A host leaving ends it for everyone. |
| `static uint LocalPeer { get; }` | This player's number, 0 until it is online. |
| `static event Action<uint> PeerJoined` | Another player joined the session. |
| `static event Action<uint> PeerLeft` | Another player left the session. |
| `static uint[] Peers { get; }` | The other players of the session. |
| `static uint RemoteSender { get; }` | Who called the remote method that is running; 0 outside of one. |
| `static void SetAuthority(Entity entity, uint peer)` | The player that decides for an entity and what is under it, and alone may call its methods unless they say `RpcAttribute.AnyPeer`: the host, unless said otherwise. The host gives it, and every player follows, those who come later included; a client cannot give it. An entity goes back to the host when its player leaves, and the session forgets them when it ends. |
| `static MultiplayerState State { get; }` | How far this game is into a session. |
| `static uint TestInstance { get; }` | Among the games Play starts together in the editor, which one this is, from 1; 0 otherwise. Play connects them by itself unless told not to, and then `Multiplayer.Host` and `Multiplayer.Join` say they succeeded without changing anything. |

## MultiplayerState

`enum MultiplayerState` in `Devex`

How far a game is into a session.

| Value | Description |
| --- | --- |
| `Offline` | In no session. |
| `Connecting` | Waiting for the host to answer. |
| `Online` | In a session, as its host or as a client. |

## NativeComponentAccess

`static class NativeComponentAccess` in `Devex`

The components of an entity written in C++: those of the engine and of the game's C++ code.

| Member | Description |
| --- | --- |
| `static T Add<T>(this Entity entity)` | Adds the component with its default values, or returns the one the entity has. |
| `static T Get<T>(this Entity entity)` | The component of the entity, changed in place. Throws when the entity has none. |
| `static bool Has<T>(this Entity entity)` |  |
| `static void Remove<T>(this Entity entity)` |  |
| `static bool TryGet<T>(this Entity entity, out T view)` | The component of the entity, when it has one. |

## NativeEntityList

`ref struct NativeEntityList` in `Devex`

A list of entities of a component written in C++, edited in place.

| Member | Description |
| --- | --- |
| `Entity this[int index] { get; set; }` | The entity of an element; None when it is empty or its entity is gone. |
| `void Add(Entity value)` |  |
| `void Clear()` |  |
| `int Count { get; }` |  |
| `void Insert(int index, Entity value)` |  |
| `void RemoveAt(int index)` |  |
| `Entity[] ToArray()` |  |

## NativeList&lt;T&gt;

`ref struct NativeList<T>` in `Devex`

A list field of a component written in C++, edited in place.

| Member | Description |
| --- | --- |
| `ref T this[int index] { get; }` |  |
| `void Add(T value)` |  |
| `Span<T> AsSpan()` | The elements, valid until the list changes size. |
| `void Clear()` |  |
| `int Count { get; }` |  |
| `Span<T>.Enumerator<> GetEnumerator()` |  |
| `void Insert(int index, T value)` |  |
| `void RemoveAt(int index)` |  |
| `T[] ToArray()` |  |

## NativeStringList

`ref struct NativeStringList` in `Devex`

A list of strings of a component written in C++, edited in place.

| Member | Description |
| --- | --- |
| `string this[int index] { get; set; }` |  |
| `void Add(string value)` |  |
| `void Clear()` |  |
| `int Count { get; }` |  |
| `void Insert(int index, string value)` |  |
| `void RemoveAt(int index)` |  |
| `string[] ToArray()` |  |

## NavMeshAgent

`ref struct NavMeshAgent : IComponentView<NavMeshAgent>` in `Devex`

The NavMeshAgent component of an entity, read and written in place: `entity.Get<NavMeshAgent>()`.

| Member | Description |
| --- | --- |
| `ref float Acceleration { get; }` | The acceleration field. |
| `ref float AngularSpeed { get; }` | The angular_speed field. |
| `ref NavMeshAgentAvoidance Avoidance { get; }` | The avoidance field. |
| `ref float Height { get; }` | The height field. |
| `ref float Radius { get; }` | The radius field. |
| `ref float Speed { get; }` | The speed field. |
| `ref float StoppingDistance { get; }` | The stopping_distance field. |
| `ref Vec3 Velocity { get; }` | The velocity field. |

## NavMeshAgentAvoidance

`enum NavMeshAgentAvoidance` in `Devex`

The values of NavMeshAgent.avoidance.

| Value | Description |
| --- | --- |
| `None` |  |
| `Low` |  |
| `Medium` |  |
| `Good` |  |
| `High` |  |

## NavMeshObstacle

`ref struct NavMeshObstacle : IComponentView<NavMeshObstacle>` in `Devex`

The NavMeshObstacle component of an entity, read and written in place: `entity.Get<NavMeshObstacle>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Center { get; }` | The center field. |
| `ref NavMeshObstacleShape Shape { get; }` | The shape field. |
| `ref Vec3 Size { get; }` | The size field. |

## NavMeshObstacleShape

`enum NavMeshObstacleShape` in `Devex`

The values of NavMeshObstacle.shape.

| Value | Description |
| --- | --- |
| `Box` |  |
| `Cylinder` |  |

## NavMeshSurface

`ref struct NavMeshSurface : IComponentView<NavMeshSurface>` in `Devex`

The NavMeshSurface component of an entity, read and written in place: `entity.Get<NavMeshSurface>()`.

| Member | Description |
| --- | --- |
| `ref float AgentHeight { get; }` | The agent_height field. |
| `ref float AgentMaxClimb { get; }` | The agent_max_climb field. |
| `ref float AgentMaxSlope { get; }` | The agent_max_slope field. |
| `ref float AgentRadius { get; }` | The agent_radius field. |
| `ref float CellHeight { get; }` | The cell_height field. |
| `ref float CellSize { get; }` | The cell_size field. |
| `ref AssetId NavMesh { get; }` | The nav_mesh field. |
| `ref int TileSize { get; }` | The tile_size field. |

## Navigation

`static class Navigation` in `Devex`

The navigation of the scene: NavMeshAgent components walk the navigation mesh of its NavMeshSurface to the destinations given here, and paths along it are found on demand.

| Member | Description |
| --- | --- |
| `static Vec3[] FindPath(Vec3 from, Vec3 to)` | The corners of the shortest path along the navigation mesh; empty when there is none. |
| `static bool HasDestination(Entity agent)` | Whether the agent walks to a destination; false once it arrived. |
| `static bool Raycast(Vec3 from, Vec3 to, out Vec3 position, out Vec3 normal)` | Walks a straight line along the navigation mesh; true when it leaves the mesh, at the position given. |
| `static float RemainingDistance(Entity agent)` | How far the agent still has to walk along its path. |
| `static bool SamplePosition(Vec3 point, float maxDistance, out Vec3 position)` | The point of the navigation mesh closest to a point, within a distance. |
| `static bool SetDestination(Entity agent, Vec3 destination)` | Sends an agent to the point of the navigation mesh closest to a destination; false when the destination is far from the mesh. |
| `static void Stop(Entity agent)` | Stops the agent where it is. |

## NetworkSpawner

`ref struct NetworkSpawner : IComponentView<NetworkSpawner>` in `Devex`

The NetworkSpawner component of an entity, read and written in place: `entity.Get<NetworkSpawner>()`.

## NetworkSync

`ref struct NetworkSync : IComponentView<NetworkSync>` in `Devex`

The NetworkSync component of an entity, read and written in place: `entity.Get<NetworkSync>()`.

| Member | Description |
| --- | --- |
| `NativeStringList Fields { get; }` | The fields field. |
| `ref float Rate { get; }` | The rate field. |
| `ref float Smoothing { get; }` | The smoothing field. |

## Parallax2D

`ref struct Parallax2D : IComponentView<Parallax2D>` in `Devex`

The Parallax2D component of an entity, read and written in place: `entity.Get<Parallax2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec2 Autoscroll { get; }` | The autoscroll field. |
| `ref Vec2 RepeatSize { get; }` | The repeat_size field. |
| `ref Vec2 ScrollOffset { get; }` | The scroll_offset field. |
| `ref Vec2 ScrollScale { get; }` | The scroll_scale field. |

## ParticleEmitter

`ref struct ParticleEmitter : IComponentView<ParticleEmitter>` in `Devex`

The ParticleEmitter component of an entity, read and written in place: `entity.Get<ParticleEmitter>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Acceleration { get; }` | The acceleration field. |
| `ref AssetId AlphaCurve { get; }` | The alpha_curve field. |
| `ref float Angle { get; }` | The angle field. |
| `ref ParticleEmitterBlend Blend { get; }` | The blend field. |
| `ref float Bounce { get; }` | The bounce field. |
| `ref Vec3 BoxSize { get; }` | The box_size field. |
| `ref int Burst { get; }` | The burst field. |
| `ref bool Collide { get; }` | The collide field. |
| `ref Vec4 Color { get; }` | The color field. |
| `ref float Drag { get; }` | The drag field. |
| `ref float Duration { get; }` | The duration field. |
| `ref Vec4 EndColor { get; }` | The end_color field. |
| `ref float Friction { get; }` | The friction field. |
| `ref bool FromShell { get; }` | The from_shell field. |
| `ref float Gravity { get; }` | The gravity field. |
| `ref float InheritVelocity { get; }` | The inherit_velocity field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref Vec2 Lifetime { get; }` | The lifetime field. |
| `ref float LifetimeLoss { get; }` | The lifetime_loss field. |
| `ref bool Lit { get; }` | The lit field. |
| `ref bool Looping { get; }` | The looping field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref int MaxParticles { get; }` | The max_particles field. |
| `ref float Noise { get; }` | The noise field. |
| `ref float NoiseFrequency { get; }` | The noise_frequency field. |
| `ref float NoiseSpeed { get; }` | The noise_speed field. |
| `ref bool PlayOnStart { get; }` | The play_on_start field. |
| `ref bool Prewarm { get; }` | The prewarm field. |
| `ref float Radius { get; }` | The radius field. |
| `ref float RandomDirection { get; }` | The random_direction field. |
| `ref bool RandomFrame { get; }` | The random_frame field. |
| `ref float Rate { get; }` | The rate field. |
| `ref float RateOverDistance { get; }` | The rate_over_distance field. |
| `ref ParticleEmitterRenderMode RenderMode { get; }` | The render_mode field. |
| `ref Vec2 Rotation { get; }` | The rotation field. |
| `ref uint Seed { get; }` | The seed field. |
| `ref ParticleEmitterShape Shape { get; }` | The shape field. |
| `ref int SheetColumns { get; }` | The sheet_columns field. |
| `ref float SheetCycles { get; }` | The sheet_cycles field. |
| `ref int SheetRows { get; }` | The sheet_rows field. |
| `ref Vec2 Size { get; }` | The size field. |
| `ref AssetId SizeCurve { get; }` | The size_curve field. |
| `ref float Softness { get; }` | The softness field. |
| `ref ParticleEmitterSpace Space { get; }` | The space field. |
| `ref Vec2 Speed { get; }` | The speed field. |
| `ref AssetId SpeedCurve { get; }` | The speed_curve field. |
| `ref Vec2 Spin { get; }` | The spin field. |
| `ref float Stretch { get; }` | The stretch field. |
| `ref int SubEmitCount { get; }` | The sub_emit_count field. |
| `ref ParticleEmitterSubEmitOn SubEmitOn { get; }` | The sub_emit_on field. |
| `Entity SubEmitter { get; set; }` | The sub_emitter field. |
| `ref AssetId Texture { get; }` | The texture field. |
| `ref float TrailTime { get; }` | The trail_time field. |
| `ref float TrailWidth { get; }` | The trail_width field. |
| `ref bool Trails { get; }` | The trails field. |

## ParticleEmitterBlend

`enum ParticleEmitterBlend` in `Devex`

The values of ParticleEmitter.blend.

| Value | Description |
| --- | --- |
| `Alpha` |  |
| `Additive` |  |

## ParticleEmitterRenderMode

`enum ParticleEmitterRenderMode` in `Devex`

The values of ParticleEmitter.render_mode.

| Value | Description |
| --- | --- |
| `Billboard` |  |
| `Stretched` |  |
| `Horizontal` |  |
| `Vertical` |  |

## ParticleEmitterShape

`enum ParticleEmitterShape` in `Devex`

The values of ParticleEmitter.shape.

| Value | Description |
| --- | --- |
| `Point` |  |
| `Sphere` |  |
| `Hemisphere` |  |
| `Cone` |  |
| `Box` |  |
| `Circle` |  |

## ParticleEmitterSpace

`enum ParticleEmitterSpace` in `Devex`

The values of ParticleEmitter.space.

| Value | Description |
| --- | --- |
| `World` |  |
| `Local` |  |

## ParticleEmitterSubEmitOn

`enum ParticleEmitterSubEmitOn` in `Devex`

The values of ParticleEmitter.sub_emit_on.

| Value | Description |
| --- | --- |
| `Death` |  |
| `Collision` |  |

## Particles

`static class Particles` in `Devex`

The particles of the game: the ParticleEmitter components of the scene, which emit by themselves when they play on start, and which code plays, stops and bursts.

| Member | Description |
| --- | --- |
| `static int Count(Entity emitter)` | The particles alive. |
| `static void Emit(Entity emitter, int count)` | Emits particles at once, whether the emitter plays or not: sparks where a ball lands. |
| `static Vec3 Gravity { get; set; }` | What pulls every particle down, times the gravity of its emitter: (0, -9.81, 0) at first. |
| `static bool IsPlaying(Entity emitter)` | While it emits, or particles it emitted are alive. |
| `static void Pause(Entity emitter)` | Holds the emitter and its particles where they are. |
| `static void Play(Entity emitter)` | Emits again from the start of a cycle, with its burst. |
| `static void Resume(Entity emitter)` |  |
| `static void Stop(Entity emitter, bool clear = false)` | Stops emitting; the particles alive finish their life, or vanish with clear. |

## Path3D

`ref struct Path3D : IComponentView<Path3D>` in `Devex`

The Path3D component of an entity, read and written in place: `entity.Get<Path3D>()`.

| Member | Description |
| --- | --- |
| `ref bool Closed { get; }` | The closed field. |
| `NativeList<Vec3> HandlesIn { get; }` | The handles_in field. |
| `NativeList<Vec3> HandlesOut { get; }` | The handles_out field. |
| `NativeList<Vec3> Points { get; }` | The points field. |

## PathFollower

`ref struct PathFollower : IComponentView<PathFollower>` in `Devex`

The PathFollower component of an entity, read and written in place: `entity.Get<PathFollower>()`.

| Member | Description |
| --- | --- |
| `ref float Distance { get; }` | The distance field. |
| `ref PathFollowerEnd End { get; }` | The end field. |
| `ref bool Orient { get; }` | The orient field. |
| `Entity Path { get; set; }` | The path field. |
| `ref bool Playing { get; }` | The playing field. |
| `ref bool Reversed { get; }` | The reversed field. |
| `ref float Speed { get; }` | The speed field. |

## PathFollowerEnd

`enum PathFollowerEnd` in `Devex`

The values of PathFollower.end.

| Value | Description |
| --- | --- |
| `Stop` |  |
| `Loop` |  |
| `PingPong` |  |

## Paths

`static class Paths` in `Devex`

What the Path3D component of an entity tells, in the coordinates of the world, to place things along it or to follow it by hand. A `PathFollower` component does that without code. These walk the whole curve at each call, which is not meant for many times a frame.

| Member | Description |
| --- | --- |
| `static float ClosestDistance(Entity path, Vec3 position)` | How far along the curve is the point of it closest to a position, for a camera that follows a rail. |
| `static Vec3 DirectionAt(Entity path, float distance)` | Where the curve goes at a distance along it, normalized. |
| `static float Length(Entity path)` | The length of the curve in meters, 0 for an entity without a path. |
| `static Vec3 PositionAt(Entity path, float distance)` | The point of the curve at a distance along it in the meters of the path, which stays at its ends and goes around a closed one. |

## Physics

`static class Physics` in `Devex`

The simulation of the scene: queries, forces, and the contacts of the frame.

| Member | Description |
| --- | --- |
| `const uint AllLayers = 65535` | A mask of every collision layer. |
| `static void AddForce(Entity entity, Vec3 force)` | A force on the dynamic body of the entity during the next step, in world space. |
| `static void AddImpulse(Entity entity, Vec3 impulse)` | Changes the velocity of the dynamic body of the entity at once. |
| `static void AddImpulseAt(Entity entity, Vec3 impulse, Vec3 point)` |  |
| `static void AddTorque(Entity entity, Vec3 torque)` |  |
| `static ReadOnlySpan<JointBreak> BrokenJoints { get; }` | The joints, of 3D and 2D physics, that broke past their force or torque during the physics steps of the frame, seen during Update. A broken joint stays broken until its component changes. |
| `static ReadOnlySpan<Contact> Contacts { get; }` | The contacts that began or ended during the physics steps of the frame, seen during Update: those of 3D bodies, then those of 2D bodies. |
| `static Entity[] OverlapSphere(Vec3 center, float radius, uint layers = 65535, Entity ignore = null)` | The entities whose bodies intersect a sphere, each once. |
| `static bool Raycast(Vec3 origin, Vec3 direction, float maxDistance, out RayHit hit, uint layers = 65535, Entity ignore = null)` | The closest body along a ray, among the layers of the mask, ignoring the bodies of an entity. |
| `static bool RaycastSolid(Vec3 origin, Vec3 direction, float maxDistance, out RayHit hit, uint layers = 65535)` | The closest solid body along a ray, passing through triggers, as particles bounce off what they meet. |
| `static bool SphereCast(Vec3 origin, float radius, Vec3 direction, float maxDistance, out RayHit hit, uint layers = 65535, Entity ignore = null)` | The first body a sphere moving along the direction touches. |

## Physics2D

`static class Physics2D` in `Devex`

The 2D simulation of the scene, in the XY plane: queries and forces. Its contacts come with the others in `Physics.Contacts`, and reach OnCollisionEnter and OnTriggerEnter alike.

| Member | Description |
| --- | --- |
| `static void AddForce(Entity entity, Vec2 force)` | A force on the dynamic 2D body of the entity during the next step. |
| `static void AddImpulse(Entity entity, Vec2 impulse)` | Changes the velocity of the dynamic 2D body of the entity at once. |
| `static void AddTorque(Entity entity, float torque)` | A torque around Z on the dynamic 2D body of the entity during the next step. |
| `static Entity[] OverlapCircle(Vec2 center, float radius, uint layers = 65535, Entity ignore = null)` | The entities whose 2D bodies, triggers included, overlap a circle, each once. |
| `static bool Raycast(Vec2 origin, Vec2 direction, float maxDistance, out RayHit2D hit, uint layers = 65535, Entity ignore = null)` | The closest 2D body along a ray, among the layers of the mask, through triggers, ignoring the bodies of an entity. |

## PhysicsLayerAttribute

`class PhysicsLayerAttribute : Attribute` in `Devex`

A uint field that chooses one of the collision layers of the project.

| Member | Description |
| --- | --- |
| `new PhysicsLayerAttribute()` |  |

## PlayerSettings

`static class PlayerSettings` in `Devex`

| Member | Description |
| --- | --- |
| `static bool Fullscreen { get; set; }` | Over the whole display, borderless or not, or the window; as it is while the player has not chosen. Choosing it asks for borderless. |
| `static bool GetBool(string key, bool fallback = false)` |  |
| `static float GetFloat(string key, float fallback = 0f)` |  |
| `static int GetInt(string key, int fallback = 0)` |  |
| `static string GetString(string key, string fallback = "")` |  |
| `static float GetVolume(string group)` | The volume the player chose for an audio group, or for every sound with `Audio.Master`: 1 by default. |
| `static bool Has(string key)` |  |
| `static int MaxFrameRate { get; set; }` | The frames per second the player allows, 0 for no limit, without `PlayerSettings.VSync`: with it, the display decides. What the project says while they have not chosen. |
| `static void Remove(string key)` |  |
| `static void SetBool(string key, bool value)` |  |
| `static void SetFloat(string key, float value)` |  |
| `static void SetInt(string key, int value)` |  |
| `static void SetString(string key, string value)` |  |
| `static void SetVolume(string group, float volume)` | Sets the volume the player chose, from 0 to 1; it multiplies the volumes the game sets. |
| `static void SetWindowSize(int width, int height)` | Gives the window this size, centered, now and at the next launches. |
| `static bool VSync { get; set; }` | Waits for the display between frames: it then sets the rate, at its own refresh rate. What the project says while the player has not chosen. |
| `static WindowMode WindowMode { get; set; }` | How the window takes the screen; as it is while the player has not chosen. |
| `static Vec2 WindowSize { get; }` | The size of the window the player chose, out of full screen; zero while they have not chosen. |

## PointLight

`ref struct PointLight : IComponentView<PointLight>` in `Devex`

The PointLight component of an entity, read and written in place: `entity.Get<PointLight>()`.

| Member | Description |
| --- | --- |
| `ref bool CastShadows { get; }` | The cast_shadows field. |
| `ref Vec3 Color { get; }` | The color field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref float Range { get; }` | The range field. |
| `ref float Size { get; }` | The size field. |
| `ref float Temperature { get; }` | The temperature field. |

## PointLight2D

`ref struct PointLight2D : IComponentView<PointLight2D>` in `Devex`

The PointLight2D component of an entity, read and written in place: `entity.Get<PointLight2D>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Color { get; }` | The color field. |
| `ref float Energy { get; }` | The energy field. |
| `ref float Falloff { get; }` | The falloff field. |
| `ref float Height { get; }` | The height field. |
| `ref uint ItemMask { get; }` | The item_mask field. |
| `ref float Radius { get; }` | The radius field. |
| `ref uint ShadowMask { get; }` | The shadow_mask field. |
| `ref float ShadowSoftness { get; }` | The shadow_softness field. |
| `ref bool Shadows { get; }` | The shadows field. |

## Polygon2D

`ref struct Polygon2D : IComponentView<Polygon2D>` in `Devex`

The Polygon2D component of an entity, read and written in place: `entity.Get<Polygon2D>()`.

| Member | Description |
| --- | --- |
| `ref bool Antialiased { get; }` | The antialiased field. |
| `ref Polygon2DBlend Blend { get; }` | The blend field. |
| `ref Vec4 Color { get; }` | The color field. |
| `NativeStringList InstanceShaderParameters { get; }` | The instance_shader_parameters field. |
| `NativeList<Vec4> InstanceShaderValues { get; }` | The instance_shader_values field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref uint LightMask { get; }` | The light_mask field. |
| `ref bool Lit { get; }` | The lit field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref int Order { get; }` | The order field. |
| `NativeList<Vec2> Points { get; }` | The points field. |
| `string SortingLayer { get; set; }` | The sorting_layer field. |
| `ref AssetId Texture { get; }` | The texture field. |
| `ref Vec2 TextureOffset { get; }` | The texture_offset field. |
| `ref float TextureRotation { get; }` | The texture_rotation field. |
| `ref Vec2 TextureSize { get; }` | The texture_size field. |
| `ref bool Unshaded { get; }` | The unshaded field. |
| `NativeList<Vec2> Uvs { get; }` | The uvs field. |
| `NativeList<Vec4> VertexColors { get; }` | The vertex_colors field. |

## Polygon2DBlend

`enum Polygon2DBlend` in `Devex`

The values of Polygon2D.blend.

| Value | Description |
| --- | --- |
| `Alpha` |  |
| `Additive` |  |
| `Subtract` |  |
| `Multiply` |  |
| `Premultiplied` |  |

## PolygonCollider2D

`ref struct PolygonCollider2D : IComponentView<PolygonCollider2D>` in `Devex`

The PolygonCollider2D component of an entity, read and written in place: `entity.Get<PolygonCollider2D>()`.

| Member | Description |
| --- | --- |
| `ref bool OneWay { get; }` | The one_way field. |
| `NativeList<Vec2> Points { get; }` | The points field. |
| `ref bool Trigger { get; }` | The trigger field. |

## PostProcessVolume

`ref struct PostProcessVolume : IComponentView<PostProcessVolume>` in `Devex`

The PostProcessVolume component of an entity, read and written in place: `entity.Get<PostProcessVolume>()`.

| Member | Description |
| --- | --- |
| `ref float AmbientOcclusion { get; }` | The ambient_occlusion field. |
| `ref float Aperture { get; }` | The aperture field. |
| `ref bool AutoFocus { get; }` | The auto_focus field. |
| `ref float BlendDistance { get; }` | The blend_distance field. |
| `ref float Bloom { get; }` | The bloom field. |
| `ref float BloomThreshold { get; }` | The bloom_threshold field. |
| `ref float ChromaticAberration { get; }` | The chromatic_aberration field. |
| `ref Vec3 ColorFilter { get; }` | The color_filter field. |
| `ref float Contrast { get; }` | The contrast field. |
| `ref bool DepthOfField { get; }` | The depth_of_field field. |
| `ref float ExposureCompensation { get; }` | The exposure_compensation field. |
| `ref float FocusDistance { get; }` | The focus_distance field. |
| `ref bool Global { get; }` | The global field. |
| `ref float Grain { get; }` | The grain field. |
| `ref float MotionBlur { get; }` | The motion_blur field. |
| `ref bool OverrideAmbientOcclusion { get; }` | The override_ambient_occlusion field. |
| `ref bool OverrideBloom { get; }` | The override_bloom field. |
| `ref bool OverrideChromaticAberration { get; }` | The override_chromatic_aberration field. |
| `ref bool OverrideColorFilter { get; }` | The override_color_filter field. |
| `ref bool OverrideContrast { get; }` | The override_contrast field. |
| `ref bool OverrideDepthOfField { get; }` | The override_depth_of_field field. |
| `ref bool OverrideExposure { get; }` | The override_exposure field. |
| `ref bool OverrideGrain { get; }` | The override_grain field. |
| `ref bool OverrideMotionBlur { get; }` | The override_motion_blur field. |
| `ref bool OverrideSaturation { get; }` | The override_saturation field. |
| `ref bool OverrideScreenReflections { get; }` | The override_screen_reflections field. |
| `ref bool OverrideVignette { get; }` | The override_vignette field. |
| `ref bool OverrideWhiteBalance { get; }` | The override_white_balance field. |
| `ref int Priority { get; }` | The priority field. |
| `ref float Saturation { get; }` | The saturation field. |
| `ref float ScreenReflections { get; }` | The screen_reflections field. |
| `ref Vec3 Size { get; }` | The size field. |
| `ref float Temperature { get; }` | The temperature field. |
| `ref float Tint { get; }` | The tint field. |
| `ref float Vignette { get; }` | The vignette field. |
| `ref float Weight { get; }` | The weight field. |

## Prefabs

`static class Prefabs` in `Devex`

Prefabs placed by the game while it plays.

| Member | Description |
| --- | --- |
| `static Entity Instantiate(AssetId prefab, Entity parent = null)` | A new instance of the prefab, under a parent or at the root; None when it cannot be loaded. |
| `static Entity Instantiate(AssetId prefab, Vec3 position, Entity parent = null)` | A new instance of the prefab, placed at a position of its parent (of the world at the root). |

## ProfileScope

`struct ProfileScope : IDisposable` in `Devex`

A zone of the profiler, which ends when it is disposed.

| Member | Description |
| --- | --- |
| `void Dispose()` | Ends the zone. |

## Profiler

`static class Profiler` in `Devex`

Measures where the time of a frame goes. The engine already measures its own phases, each C# component type and each system; a zone of your own shows beside them in the Profiler panel of the editor: using (Profiler.Scope("Find a path")) { ... }

| Member | Description |
| --- | --- |
| `static bool IsEnabled { get; }` | Whether the engine measures zones: while the Profiler panel of the editor, or of the tools shown over a game, is open. Otherwise a zone costs almost nothing. |
| `static ProfileScope Scope(string name)` | Measures until the returned scope is disposed. |

## ProjectSettings

`static class ProjectSettings` in `Devex`

The settings of the project by their paths, as Project Settings shows them: those of the engine, such as "display/window/size/mode", and those the project adds, such as "game/difficulty". On a platform, a setting takes the value the project gives it there. Each getter gives back its fallback when the project has no such setting, or one of another kind: a number reads from a whole number or a boolean too, and a vector fills the parts it lacks from the fallback.

| Member | Description |
| --- | --- |
| `static bool GetBool(string path, bool fallback = false)` | A setting that is on or off. |
| `static float GetFloat(string path, float fallback = 0f)` | A number. |
| `static int GetInt(string path, int fallback = 0)` | A whole number; a real number is rounded. |
| `static string GetString(string path, string fallback = "")` | A text: the word of a choice, the path of a scene, or the identifier of a texture. |
| `static Vec2 GetVec2(string path, Vec2 fallback = null)` | Two numbers, such as a size. |
| `static Vec3 GetVec3(string path, Vec3 fallback = null)` | Three numbers, such as the gravity. |
| `static Vec4 GetVec4(string path, Vec4 fallback = null)` | Four numbers, such as a colour: red, green, blue and alpha. |
| `static bool Has(string path)` | Whether the engine or the project has a setting at this path. |

## Quat

`struct Quat` in `Devex`

A rotation, stored like the engine's math::Quat: x, y, z then w.

| Member | Description |
| --- | --- |
| `new Quat(float x, float y, float z, float w)` |  |
| `static Quat AngleAxis(float radians, Vec3 axis)` | A rotation of an angle in radians around an axis, which must be normalized. |
| `static readonly Quat Identity` |  |
| `override string ToString()` |  |
| `float W` |  |
| `float X` |  |
| `float Y` |  |
| `float Z` |  |
| `static Quat op_Multiply(Quat left, Quat right)` |  |
| `static Vec3 op_Multiply(Quat rotation, Vec3 direction)` | Turns a direction by this rotation. |

## RayHit

`struct RayHit` in `Devex`

What a ray or a moving sphere hit.

| Member | Description |
| --- | --- |
| `float Distance` |  |
| `Entity Entity` | The entity of the body hit: the entity of its RigidBody, or of its collider. |
| `Vec3 Normal` |  |
| `Vec3 Point` |  |

## RayHit2D

`struct RayHit2D` in `Devex`

What a 2D ray hit.

| Member | Description |
| --- | --- |
| `float Distance` |  |
| `Entity Entity` | The entity of the body hit: the entity of its RigidBody2D, or of its collider. |
| `Vec2 Normal` |  |
| `Vec2 Point` |  |

## ReflectionProbe

`ref struct ReflectionProbe : IComponentView<ReflectionProbe>` in `Devex`

The ReflectionProbe component of an entity, read and written in place: `entity.Get<ReflectionProbe>()`.

| Member | Description |
| --- | --- |
| `ref float BlendDistance { get; }` | The blend_distance field. |
| `ref bool BoxProjection { get; }` | The box_projection field. |
| `ref AssetId Capture { get; }` | The capture field. |
| `ref Vec3 CaptureOffset { get; }` | The capture_offset field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref ReflectionProbeResolution Resolution { get; }` | The resolution field. |
| `ref Vec3 Size { get; }` | The size field. |

## ReflectionProbeResolution

`enum ReflectionProbeResolution` in `Devex`

The values of ReflectionProbe.resolution.

| Value | Description |
| --- | --- |
| `_128` |  |
| `_256` |  |
| `_512` |  |

## RigidBody

`ref struct RigidBody : IComponentView<RigidBody>` in `Devex`

The RigidBody component of an entity, read and written in place: `entity.Get<RigidBody>()`.

| Member | Description |
| --- | --- |
| `ref float AngularDamping { get; }` | The angular_damping field. |
| `ref Vec3 AngularVelocity { get; }` | The angular_velocity field. |
| `ref bool ContinuousCollision { get; }` | The continuous_collision field. |
| `ref float Friction { get; }` | The friction field. |
| `ref float GravityScale { get; }` | The gravity_scale field. |
| `ref uint Layer { get; }` | The layer field. |
| `ref float LinearDamping { get; }` | The linear_damping field. |
| `ref Vec3 LinearVelocity { get; }` | The linear_velocity field. |
| `ref bool LockRotationX { get; }` | The lock_rotation_x field. |
| `ref bool LockRotationY { get; }` | The lock_rotation_y field. |
| `ref bool LockRotationZ { get; }` | The lock_rotation_z field. |
| `ref float Mass { get; }` | The mass field. |
| `ref float Restitution { get; }` | The restitution field. |
| `ref RigidBodyType Type { get; }` | The type field. |

## RigidBody2D

`ref struct RigidBody2D : IComponentView<RigidBody2D>` in `Devex`

The RigidBody2D component of an entity, read and written in place: `entity.Get<RigidBody2D>()`.

| Member | Description |
| --- | --- |
| `ref float AngularDamping { get; }` | The angular_damping field. |
| `ref float AngularVelocity { get; }` | The angular_velocity field. |
| `ref bool ContinuousCollision { get; }` | The continuous_collision field. |
| `ref bool FixedRotation { get; }` | The fixed_rotation field. |
| `ref float Friction { get; }` | The friction field. |
| `ref float GravityScale { get; }` | The gravity_scale field. |
| `ref uint Layer { get; }` | The layer field. |
| `ref float LinearDamping { get; }` | The linear_damping field. |
| `ref Vec2 LinearVelocity { get; }` | The linear_velocity field. |
| `ref float Mass { get; }` | The mass field. |
| `ref float Restitution { get; }` | The restitution field. |
| `ref RigidBody2DType Type { get; }` | The type field. |

## RigidBody2DType

`enum RigidBody2DType` in `Devex`

The values of RigidBody2D.type.

| Value | Description |
| --- | --- |
| `Static` |  |
| `Kinematic` |  |
| `Dynamic` |  |

## RigidBodyType

`enum RigidBodyType` in `Devex`

The values of RigidBody.type.

| Value | Description |
| --- | --- |
| `Static` |  |
| `Kinematic` |  |
| `Dynamic` |  |

## RpcAttribute

`class RpcAttribute : Attribute` in `Devex`

A method of a component that other players can call with `Component.Rpc` and `Component.RpcId`. By default only the authority of the entity may call it, and it runs on the other players' games. Its parameters are booleans, numbers, enums, strings, vectors, quaternions, entities, identifiers and arrays of bytes.

| Member | Description |
| --- | --- |
| `new RpcAttribute()` |  |
| `bool AnyPeer { get; set; }` | Any player may call it, rather than only the authority of the entity. |
| `bool CallLocal { get; set; }` | It also runs on the game that calls it, at once. |
| `bool Reliable { get; set; }` | It arrives, in order. Otherwise it may be lost, which suits what the next call replaces. |

## SaveSlot

`class SaveSlot` in `Devex`

A save as a list of saves shows it.

| Member | Description |
| --- | --- |
| `new SaveSlot()` |  |
| `bool HasScene { get; init; }` | Whether loading it brings back the scene it saved. |
| `bool HasThumbnail { get; init; }` |  |
| `string Label { get; init; }` | What the game called it when saving: "Chapter 2", the name of a place. |
| `string Name { get; init; }` |  |
| `double PlayTime { get; init; }` | Seconds played until then. |
| `AssetId Scene { get; init; }` |  |
| `string SceneName { get; init; }` |  |
| `AssetId Thumbnail { get; }` | The picture of the save as a texture a UiImage shows, or an invalid asset while there is none. |
| `DateTime Time { get; init; }` | When it was written, in the local time of the machine. |
| `int Version { get; init; }` | The version the game gave what it saved. |

## Saves

`static class Saves` in `Devex`

The saves of the game, in the folder of the player. A save is an object of the game, whose public fields are written as those of a component are, with the scene that plays and a picture of it: public class Progress { public int Level; public List<string> Items = []; } Saves.Save("1", progress, label: "Level 2"); Progress? loaded = Saves.Load<Progress>("1"); Loading a save that kept its scene puts that scene back at the end of the frame; its Start runs with `Saves.RestoredSlot` set, to leave alone what the save brought back. Fields the object no longer has are skipped and new ones keep their defaults, so that older saves still load.

| Member | Description |
| --- | --- |
| `static void Delete(string slot)` | Removes the save of the slot, its picture and the save it kept. |
| `static bool Exists(string slot)` |  |
| `static SaveSlot Find(string slot)` | The save of the slot, or null when it has none. |
| `static SaveSlot[] List()` | Every save, the most recent first. |
| `static T Load<T>(string slot, bool restoreScene = true)` | Reads the save of the slot, or null when it has none. With `restoreScene`, the scene it kept replaces the one that plays at the end of the frame, and the time played carries on from it. |
| `static double PlayTime { get; }` | Seconds played, carried on from the save loaded last. |
| `static string RestoredSlot { get; }` | The slot the scene that plays came back from, while its Start runs; null otherwise. |
| `static void Save<T>(string slot, T data, string label = "", bool scene = true, bool thumbnail = true, int version = 0)` | Writes the object into the slot, keeping the save it held beside it. |
| `static AssetId Thumbnail(string slot)` | The picture of the save as a texture a UiImage shows, or an invalid asset while there is none. |

## Scene

`class Scene` in `Devex`

The scene the game plays: its entities, their hierarchy and their components.

| Member | Description |
| --- | --- |
| `T AddComponent<T>(Entity entity)` | Adds a C# component to an entity, or returns the one it already has. |
| `IEnumerable<Entity> Children(Entity entity)` | The children of an entity, in order. |
| `Entity CreateEntity(string name)` | Creates an entity without a parent. |
| `static Scene Current { get; }` | The scene that plays, which entities and components refer to. |
| `void Destroy(Entity entity)` | Destroys an entity and its descendants. |
| `Entity[] EntitiesWith<T1, T2>()` | The entities that have both components. |
| `Entity[] EntitiesWith<T>()` | The entities that have a component of the engine, or of the C++ code of the game, as they are when it is called: `foreach (Entity body in scene.EntitiesWith<RigidBody>())`. |
| `Entity Find(string name)` | The first entity with this name, or None. |
| `Entity FirstChild(Entity entity)` |  |
| `Entity FirstRoot { get; }` |  |
| `T GetComponent<T>(Entity entity)` | The C# component of an entity, or null. |
| `bool HasTransform(Entity entity)` |  |
| `IEnumerable<T> Components<T>()` | Every C# component of this type in the scene. |
| `bool IsAlive(Entity entity)` |  |
| `string Name(Entity entity)` |  |
| `Entity NextSibling(Entity entity)` |  |
| `Entity Parent(Entity entity)` |  |
| `void RemoveComponent<T>(Entity entity)` |  |
| `Entity Resolve(Uuid uuid)` | The entity with this UUID, or None. |
| `IEnumerable<Entity> Roots { get; }` | The root entities in hierarchy order; autoloads precede the current level. |
| `void SetName(Entity entity, string name)` |  |
| `void SetParent(Entity child, Entity parent)` | Moves an entity under a new parent, or to the roots when the parent is None. |
| `Transform TransformOf(Entity entity)` | The Transform of an entity, changed in place. The entity must have one. |
| `Uuid UuidOf(Entity entity)` | The UUID of an entity; nil when it is not alive. |
| `Matrix4x4 WorldMatrix(Entity entity)` | The current world pose, including physics interpolation during LateUpdate. |
| `Vec3 WorldPosition(Entity entity)` | Where the entity is in the world, once the engine has updated the transforms. |

## Screen

`static class Screen` in `Devex`

The window the game draws in.

| Member | Description |
| --- | --- |
| `static void Center()` | Centers the window on its display. |
| `static float DisplayScale { get; }` | The scale the system gives the display of the window: 1.5 at 150 %. |
| `static float FrameRate { get; }` | How many frames the game draws per second, whatever `Time.Scale`, averaged over the last moments. |
| `static bool Fullscreen { get; set; }` | Borderless over the whole display. PlayerSettings.Fullscreen does the same and keeps the choice of the player for the next time the game starts. |
| `static bool IsMaximized { get; }` |  |
| `static bool IsMinimized { get; }` |  |
| `static void Maximize()` |  |
| `static void Restore()` | Leaves the maximized or minimized state. |
| `static void SetSize(int width, int height)` | Resizes the window, in the coordinates of the window (which differ from pixels on a display scaled by the system), first putting it back to its normal state. |
| `static void SetTitle(string title)` | The words in the title bar of the window. |
| `static Vec2 Size { get; }` | Its size in pixels, or that of the game in its own units when its project stretches it to the window (display/window/stretch/mode), as Godot gives the size of its viewport. |
| `static Vec2 UsableSize { get; }` | What the display leaves to windows, without the task bars and the like, in pixels: the sizes it makes sense to offer. |

## SkinnedMeshRenderer

`ref struct SkinnedMeshRenderer : IComponentView<SkinnedMeshRenderer>` in `Devex`

The SkinnedMeshRenderer component of an entity, read and written in place: `entity.Get<SkinnedMeshRenderer>()`.

| Member | Description |
| --- | --- |
| `NativeStringList BlendShapeNames { get; }` | The blend_shape_names field. |
| `NativeList<float> BlendShapeWeights { get; }` | The blend_shape_weights field. |
| `NativeEntityList Bones { get; }` | The bones field. |
| `ref bool CastShadows { get; }` | The cast_shadows field. |
| `NativeStringList InstanceShaderParameters { get; }` | The instance_shader_parameters field. |
| `NativeList<Vec4> InstanceShaderValues { get; }` | The instance_shader_values field. |
| `ref float LodBias { get; }` | The lod_bias field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref AssetId Mesh { get; }` | The mesh field. |

## SliderJoint

`ref struct SliderJoint : IComponentView<SliderJoint>` in `Devex`

The SliderJoint component of an entity, read and written in place: `entity.Get<SliderJoint>()`.

| Member | Description |
| --- | --- |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref float BreakTorque { get; }` | The break_torque field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |
| `ref float LowerLimit { get; }` | The lower_limit field. |
| `ref float MaxMotorForce { get; }` | The max_motor_force field. |
| `ref float MotorSpeed { get; }` | The motor_speed field. |
| `ref float UpperLimit { get; }` | The upper_limit field. |
| `ref bool UseLimits { get; }` | The use_limits field. |
| `ref bool UseMotor { get; }` | The use_motor field. |

## SliderJoint2D

`ref struct SliderJoint2D : IComponentView<SliderJoint2D>` in `Devex`

The SliderJoint2D component of an entity, read and written in place: `entity.Get<SliderJoint2D>()`.

| Member | Description |
| --- | --- |
| `Entity BodyA { get; set; }` | The body_a field. |
| `Entity BodyB { get; set; }` | The body_b field. |
| `ref float BreakForce { get; }` | The break_force field. |
| `ref float BreakTorque { get; }` | The break_torque field. |
| `ref bool Broken { get; }` | The broken field. |
| `ref bool CollideConnected { get; }` | The collide_connected field. |
| `ref float LowerLimit { get; }` | The lower_limit field. |
| `ref float MaxMotorForce { get; }` | The max_motor_force field. |
| `ref float MotorSpeed { get; }` | The motor_speed field. |
| `ref float UpperLimit { get; }` | The upper_limit field. |
| `ref bool UseLimits { get; }` | The use_limits field. |
| `ref bool UseMotor { get; }` | The use_motor field. |

## SphereCollider

`ref struct SphereCollider : IComponentView<SphereCollider>` in `Devex`

The SphereCollider component of an entity, read and written in place: `entity.Get<SphereCollider>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Center { get; }` | The center field. |
| `ref float Radius { get; }` | The radius field. |
| `ref bool Trigger { get; }` | The trigger field. |

## SpotLight

`ref struct SpotLight : IComponentView<SpotLight>` in `Devex`

The SpotLight component of an entity, read and written in place: `entity.Get<SpotLight>()`.

| Member | Description |
| --- | --- |
| `ref bool CastShadows { get; }` | The cast_shadows field. |
| `ref Vec3 Color { get; }` | The color field. |
| `ref float InnerAngle { get; }` | The inner_angle field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref float OuterAngle { get; }` | The outer_angle field. |
| `ref float Range { get; }` | The range field. |
| `ref float Size { get; }` | The size field. |
| `ref float Temperature { get; }` | The temperature field. |

## SpriteAnimations

`static class SpriteAnimations` in `Devex`

Frame by frame animation of sprites: the SpriteAnimator components, which show the frames of an animation of their sprite frames on the SpriteRenderer of their entity.

| Member | Description |
| --- | --- |
| `static void Play(this SpriteAnimator animator, string animation)` | Plays an animation by name. Another animation starts from its first frame; the one already playing goes on, so that this can be called every frame; one that ended starts again. |

## SpriteAnimator

`ref struct SpriteAnimator : IComponentView<SpriteAnimator>` in `Devex`

The SpriteAnimator component of an entity, read and written in place: `entity.Get<SpriteAnimator>()`.

| Member | Description |
| --- | --- |
| `string Animation { get; set; }` | The animation field. |
| `ref int Frame { get; }` | The frame field. |
| `ref AssetId Frames { get; }` | The frames field. |
| `ref bool Playing { get; }` | The playing field. |
| `ref float Speed { get; }` | The speed field. |

## SpriteRenderer

`ref struct SpriteRenderer : IComponentView<SpriteRenderer>` in `Devex`

The SpriteRenderer component of an entity, read and written in place: `entity.Get<SpriteRenderer>()`.

| Member | Description |
| --- | --- |
| `ref SpriteRendererBlend Blend { get; }` | The blend field. |
| `ref Vec4 Color { get; }` | The color field. |
| `ref SpriteRendererDrawMode DrawMode { get; }` | The draw_mode field. |
| `ref bool FlipX { get; }` | The flip_x field. |
| `ref bool FlipY { get; }` | The flip_y field. |
| `NativeStringList InstanceShaderParameters { get; }` | The instance_shader_parameters field. |
| `NativeList<Vec4> InstanceShaderValues { get; }` | The instance_shader_values field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref uint LightMask { get; }` | The light_mask field. |
| `ref bool Lit { get; }` | The lit field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref int Order { get; }` | The order field. |
| `ref Vec2 Size { get; }` | The size field. |
| `string SortingLayer { get; set; }` | The sorting_layer field. |
| `ref AssetId Sprite { get; }` | The sprite field. |
| `ref bool Unshaded { get; }` | The unshaded field. |

## SpriteRendererBlend

`enum SpriteRendererBlend` in `Devex`

The values of SpriteRenderer.blend.

| Value | Description |
| --- | --- |
| `Alpha` |  |
| `Additive` |  |
| `Subtract` |  |
| `Multiply` |  |
| `Premultiplied` |  |

## SpriteRendererDrawMode

`enum SpriteRendererDrawMode` in `Devex`

The values of SpriteRenderer.draw_mode.

| Value | Description |
| --- | --- |
| `Simple` |  |
| `Sliced` |  |
| `Tiled` |  |

## Sprites

`static class Sprites` in `Devex`

The sprites cut from textures.

| Member | Description |
| --- | --- |
| `static Vec2 Pivot(AssetId sprite)` | The point it stands on, from (0, 0) at its bottom-left corner to (1, 1) at its top-right one. |
| `static Vec2 Size(AssetId sprite)` | Its width and height in meters, as it is drawn; zero for a sprite that cannot be loaded. |

## SystemPhase

`enum SystemPhase` in `Devex`

When the systems and behaviours of a game run.

| Value | Description |
| --- | --- |
| `Start` | Once when the game starts, and when a component appears. |
| `FixedUpdate` | At the fixed update rate, before each physics step. |
| `Update` | Once per frame. |
| `LateUpdate` | Once per played frame, after animation and physics interpolation, for cameras and visuals. |

## Terrain

`ref struct Terrain : IComponentView<Terrain>` in `Devex`

The Terrain component of an entity, read and written in place: `entity.Get<Terrain>()`.

| Member | Description |
| --- | --- |
| `ref int AutoBaseLayer { get; }` | The auto_base_layer field. |
| `ref float AutoBlend { get; }` | The auto_blend field. |
| `ref float AutoHeight { get; }` | The auto_height field. |
| `ref int AutoHeightLayer { get; }` | The auto_height_layer field. |
| `ref float AutoSlope { get; }` | The auto_slope field. |
| `ref int AutoSlopeLayer { get; }` | The auto_slope_layer field. |
| `ref float BlendSharpness { get; }` | The blend_sharpness field. |
| `ref bool CastShadows { get; }` | The cast_shadows field. |
| `ref bool Collision { get; }` | The collision field. |
| `ref AssetId Data { get; }` | The data field. |
| `ref Vec3 GrassColor { get; }` | The grass_color field. |
| `ref float GrassDensity { get; }` | The grass_density field. |
| `ref float GrassDistance { get; }` | The grass_distance field. |
| `ref float GrassHeight { get; }` | The grass_height field. |
| `ref Vec3 GrassTipColor { get; }` | The grass_tip_color field. |
| `ref float GrassWidth { get; }` | The grass_width field. |
| `NativeList<AssetId> Layers { get; }` | The layers field. |
| `ref float Size { get; }` | The size field. |
| `ref float TextureSize { get; }` | The texture_size field. |
| `ref bool Triplanar { get; }` | The triplanar field. |
| `ref float WindSpeed { get; }` | The wind_speed field. |
| `ref float WindStrength { get; }` | The wind_strength field. |

## TerrainHit

`struct TerrainHit` in `Devex`

Where a ray met the ground of a terrain.

| Member | Description |
| --- | --- |
| `float Distance` |  |
| `Vec3 Normal` |  |
| `Vec3 Point` |  |

## Terrains

`static class Terrains` in `Devex`

The ground of the terrains of the scene: its height under a point, which way it faces, its holes, and where a ray meets it. Without a terrain entity, every terrain of the scene is looked at.

| Member | Description |
| --- | --- |
| `static bool HeightAt(Vec3 point, out float height, Entity terrain = null)` | The height in the world of the ground above or below a point; false outside it, or over a hole. |
| `static bool IsHole(Vec3 point, Entity terrain = null)` | Whether the ground has a hole there, which nothing stands on. |
| `static bool NormalAt(Vec3 point, out Vec3 normal, Entity terrain = null)` | Which way the ground faces there. |
| `static bool Raycast(Vec3 origin, Vec3 direction, float maxDistance, out TerrainHit hit, Entity terrain = null)` | Where a ray first meets the ground within the distance, passing through its holes. |

## Textures

`static class Textures` in `Devex`

The images of the game.

| Member | Description |
| --- | --- |
| `static Vec2 Size(AssetId texture)` | Its width and height in pixels, once it is loaded; zero before. |

## TileCollision

`enum TileCollision` in `Devex`

What a tile is to the game, as its tileset says.

| Value | Description |
| --- | --- |
| `None` | Walked through. |
| `Full` | Solid on every side: ground, walls. |
| `Top` | Holds up what lands on it from above, lets through what comes from below. |
| `Polygon` | A custom collision outline drawn in the tileset editor. |

## Tilemap

`ref struct Tilemap : IComponentView<Tilemap>` in `Devex`

The Tilemap component of an entity, read and written in place: `entity.Get<Tilemap>()`.

| Member | Description |
| --- | --- |
| `ref TilemapBlend Blend { get; }` | The blend field. |
| `NativeStringList Blocks { get; }` | The blocks field. |
| `ref Vec2 CellSize { get; }` | The cell_size field. |
| `ref Vec4 Color { get; }` | The color field. |
| `NativeStringList InstanceShaderParameters { get; }` | The instance_shader_parameters field. |
| `NativeList<Vec4> InstanceShaderValues { get; }` | The instance_shader_values field. |
| `ref uint LightMask { get; }` | The light_mask field. |
| `ref bool Lit { get; }` | The lit field. |
| `ref AssetId Material { get; }` | The material field. |
| `ref uint OccluderMask { get; }` | The occluder_mask field. |
| `ref int Order { get; }` | The order field. |
| `string SortingLayer { get; set; }` | The sorting_layer field. |
| `ref AssetId Tileset { get; }` | The tileset field. |
| `ref bool Unshaded { get; }` | The unshaded field. |
| `ref bool YSort { get; }` | The y_sort field. |
| `ref float YSortOrigin { get; }` | The y_sort_origin field. |

## TilemapBlend

`enum TilemapBlend` in `Devex`

The values of Tilemap.blend.

| Value | Description |
| --- | --- |
| `Alpha` |  |
| `Additive` |  |
| `Subtract` |  |
| `Multiply` |  |
| `Premultiplied` |  |

## TilemapCollider2D

`ref struct TilemapCollider2D : IComponentView<TilemapCollider2D>` in `Devex`

The TilemapCollider2D component of an entity, read and written in place: `entity.Get<TilemapCollider2D>()`.

| Member | Description |
| --- | --- |
| `ref bool Trigger { get; }` | The trigger field. |

## Tilemaps

`static class Tilemaps` in `Devex`

The Tilemap components of the scene: grids of cells painted with the tiles of a tileset, which gives them their shape. Square cell (x, y) covers [x, x + 1) by [y, y + 1) cells from the origin of its entity, y up; isometric ones go up to the right along x and up to the left along y.

| Member | Description |
| --- | --- |
| `const int FlipX = 16384` | The flags of a cell that mirror its tile, above its identifier. |
| `const int FlipY = 32768` |  |
| `const int Transposed = 65536` | The flag of a cell whose tile is first swapped across its diagonal, its right becoming its top. |
| `static Vec3 CellCenter(Entity tilemap, int x, int y)` | The middle of a cell, in the world. |
| `static int GetCell(Entity tilemap, int x, int y)` | The tile of a cell with the flags that turn it, as SetCell takes it; 0 for none. |
| `static TileCollision GetCollision(Entity tilemap, int x, int y)` | How the tile of a cell collides, None for an empty cell. |
| `static string GetData(Entity tilemap, int x, int y)` | What the tileset tells the game of the tile of a cell, such as "water"; empty for none. |
| `static Entity GetPrefab(Entity tilemap, int x, int y)` | The entity of the prefab that the tile of a cell put there, while the game runs; none when the tile has no prefab or the game destroyed it. |
| `static int GetTile(Entity tilemap, int x, int y)` | The tile of a cell, its identifier in the tileset; 0 for none. |
| `static bool PlaceStamp(Entity tilemap, string name, int x, int y)` | Paints a stamp of the tileset around a cell, as the editor does; what it leaves empty stays. False when the tileset has none of that name. |
| `static void SetCell(Entity tilemap, int x, int y, int cell)` | Paints a cell with a tile and the flags that turn it; 0 empties it. |
| `static void SetTerrain(Entity tilemap, ReadOnlySpan<(int, int)> cells, int set, int terrain)` | Paints cells with a terrain of a terrain set, or empties them with -1: each cell takes the tile that matches the cells around it, which change their tiles to match in turn, as the Terrain brush of the editor paints. |
| `static void SetTerrain(Entity tilemap, int x, int y, int set, int terrain)` |  |
| `static void SetTerrainPath(Entity tilemap, ReadOnlySpan<(int, int)> cells, int set, int terrain)` | The same along a path: each cell joins only the one before it and the one after it, in the order given, as a road or a river does. |
| `static void SetTile(Entity tilemap, int x, int y, int tile, bool flipX = false, bool flipY = false)` | Paints a cell with a tile of the tileset, mirrored or not; 0 empties it. |
| `static int Turned(int cell, int quarters)` | A cell whose tile is turned by quarters from how it is, counterclockwise: SetCell(map, x, y, Turned(tile, 1)) lays a tile on its side. |
| `static (int, int) CellAt(Entity tilemap, Vec3 point)` | The cell under a point of the world. |
| `static (int, int) FindTerrain(Entity tilemap, string name)` | The terrain set and the terrain of that name in the tileset of the tilemap; (-1, -1) when none has it. |
| `static (int, int) GetTerrain(Entity tilemap, int x, int y)` | The terrain set of the tile of a cell and the terrain of its middle, as its tileset names them; (-1, -1) for an empty cell or a tile outside the terrains. |
| `static (int, int)[] GetNeighbors(Entity tilemap, int x, int y)` | The cells across the sides of a cell: four, or six for hexagons and shifted squares. |

## Time

`static class Time` in `Devex`

Time of the game.

| Member | Description |
| --- | --- |
| `static float Delta { get; }` | Seconds since the previous frame during Update, the fixed step during FixedUpdate. |
| `static double Elapsed { get; }` | Seconds of game time since the scene started. |
| `static long Frame { get; }` | Frames since the scene started. |
| `static float Scale { get; set; }` | How fast the game runs: 1 normally, in between for slow motion, 0 to hold it for a pause menu. The interface keeps answering, and Update still runs, with a Delta of 0. It stays through scene changes. |

## Touch

`struct Touch` in `Devex`

A finger on the screen, in pixels of the window as the mouse.

| Member | Description |
| --- | --- |
| `new Touch(ulong id, Vec2 position, Vec2 delta, bool pressed, bool released)` |  |
| `readonly Vec2 Delta` | How far it moved since the previous frame. |
| `readonly ulong Id` | The same while the finger stays on the screen. |
| `readonly Vec2 Position` | Where it is, as the mouse is: in pixels, or among the units of the game when it stretches. |
| `readonly bool Pressed` | Put down this frame. |
| `readonly bool Released` | Lifted this frame: it is gone the next. |

## TrailRenderer

`ref struct TrailRenderer : IComponentView<TrailRenderer>` in `Devex`

The TrailRenderer component of an entity, read and written in place: `entity.Get<TrailRenderer>()`.

| Member | Description |
| --- | --- |
| `ref TrailRendererBlend Blend { get; }` | The blend field. |
| `ref Vec4 Color { get; }` | The color field. |
| `ref bool Emitting { get; }` | The emitting field. |
| `ref Vec4 EndColor { get; }` | The end_color field. |
| `ref float EndWidth { get; }` | The end_width field. |
| `ref float Intensity { get; }` | The intensity field. |
| `ref bool Lit { get; }` | The lit field. |
| `ref float MinDistance { get; }` | The min_distance field. |
| `ref float Softness { get; }` | The softness field. |
| `ref AssetId Texture { get; }` | The texture field. |
| `ref float Time { get; }` | The time field. |
| `ref float Width { get; }` | The width field. |

## TrailRendererBlend

`enum TrailRendererBlend` in `Devex`

The values of TrailRenderer.blend.

| Value | Description |
| --- | --- |
| `Alpha` |  |
| `Additive` |  |

## Transform

`struct Transform` in `Devex`

Position, rotation and scale of an entity, relative to its parent.

| Member | Description |
| --- | --- |
| `Vec3 Position` |  |
| `Quat Rotation` |  |
| `Vec3 Scale` |  |

## Tween

`static class Tween` in `Devex`

The tweens of the game: fields of components that go from one value to another over some time, written each frame before the interface is laid out. A tween ends with its entity.

| Member | Description |
| --- | --- |
| `static TweenHandle Fade(Entity entity, float opacity, float duration, Ease ease = OutQuad)` | Fades an element of the interface, and those inside it. |
| `static TweenHandle Move(Entity entity, Vec3 position, float duration, Ease ease = OutQuad)` | Moves the entity to a position, relative to its parent. |
| `static TweenHandle MoveBy(Entity entity, Vec3 offset, float duration, Ease ease = OutQuad)` | Moves the entity by an offset. |
| `static TweenHandle Play(in TweenSpec tween)` | Plays a tween; throws when the entity lacks the component or the field cannot be animated. |
| `static TweenHandle PlayTweener(Entity entity)` | Starts the Tweener of the entity, which does not start by itself without Play On Start. |
| `static TweenHandle Rotate(Entity entity, Vec3 degrees, float duration, Ease ease = OutQuad)` | Turns the entity to a rotation, in degrees around x, y and z. |
| `static TweenHandle Scale(Entity entity, Vec3 scale, float duration, Ease ease = OutQuad)` |  |
| `static TweenHandle To(Entity entity, string field, Vec4 to, float duration, Ease ease = OutQuad)` | Tweens any field that holds a vector, a color or a rotation. |
| `static TweenHandle To(Entity entity, string field, float to, float duration, Ease ease = OutQuad)` | Tweens any field that holds a number. |

## TweenHandle

`struct TweenHandle : IEquatable<TweenHandle>` in `Devex`

A tween or a sequence that plays: what stops it, and what a coroutine awaits. await Tween.Fade(panel, 0.0f, 0.3f);

| Member | Description |
| --- | --- |
| `bool Equals(TweenHandle other)` |  |
| `override bool Equals(object other)` |  |
| `WaitAwaiter GetAwaiter()` | Awaiting a tween waits for its end, within a coroutine or any async method. |
| `override int GetHashCode()` |  |
| `bool IsPlaying { get; }` | While it plays, waits for its delay or is paused. |
| `void Kill(bool complete = false)` | Stops it where it is, or, with complete, at its end. |
| `void Pause()` |  |
| `void Resume()` | Goes on from where Pause held it. |
| `static bool op_Equality(TweenHandle left, TweenHandle right)` |  |
| `static bool op_Inequality(TweenHandle left, TweenHandle right)` |  |

## TweenLoop

`enum TweenLoop` in `Devex`

What a tween does once it reaches its end.

| Value | Description |
| --- | --- |
| `None` | It ends. |
| `Restart` | It starts over from its start. |
| `PingPong` | It goes back to its start, then forth again. |

## TweenSequence

`class TweenSequence` in `Devex`

Tweens that play one step after the other; the tweens of a step play together. await new TweenSequence() .Append(new TweenSpec(label, "UiRect.opacity", 1.0f, 0.2f)) .AppendInterval(1.5f) .Append(new TweenSpec(label, "UiRect.opacity", 0.0f, 0.4f)) .Play();

| Member | Description |
| --- | --- |
| `new TweenSequence()` |  |
| `TweenSequence Append(TweenSpec tween)` | A step of its own, after the others. |
| `TweenSequence AppendInterval(float seconds)` | A wait after the last step. |
| `TweenSequence Join(TweenSpec tween)` | Plays with the last step, or in a first step. |
| `TweenHandle Play()` | Plays it; the handle ends with its last step. |

## TweenSpec

`struct TweenSpec` in `Devex`

A tween: a field of a component of an entity, from one value to another over some time. The field holds a number, a vector, a color or a rotation, which is given in degrees around x, y and z. new TweenSpec(door, "Transform.position", new Vec3(0, 3, 0), 1.5f) { Relative = true, Ease = Ease.InOutSine }.Play();

| Member | Description |
| --- | --- |
| `new TweenSpec(Entity entity, string field, Vec2 to, float duration)` |  |
| `new TweenSpec(Entity entity, string field, Vec3 to, float duration)` |  |
| `new TweenSpec(Entity entity, string field, Vec4 to, float duration)` |  |
| `new TweenSpec(Entity entity, string field, float to, float duration)` |  |
| `AssetId Curve` | A curve asset drawn in the editor, which replaces the ease when set. |
| `float Delay` |  |
| `float Duration` | In seconds. |
| `Ease Ease` |  |
| `Entity Entity` |  |
| `string Field` | "Component.field": "Transform.position", "UiRect.opacity", "UiImage.color", "PointLight.intensity". |
| `Vec4? From` | The start; null starts from the value the field has once the delay is over. |
| `TweenLoop Loop` |  |
| `TweenHandle Play()` | Plays it; throws when the entity lacks the component or the field cannot be animated. |
| `bool Relative` | To is added to the start rather than reached. |
| `int Repeats` | How many times it plays again once over, with a loop; -1 without end. |
| `Vec4 To` | As many components as the field has: X for a number, XYZ for a position, all four for a color. |

## Tweener

`ref struct Tweener : IComponentView<Tweener>` in `Devex`

The Tweener component of an entity, read and written in place: `entity.Get<Tweener>()`.

| Member | Description |
| --- | --- |
| `ref AssetId Curve { get; }` | The curve field. |
| `ref float Delay { get; }` | The delay field. |
| `ref float Duration { get; }` | The duration field. |
| `ref TweenerEase Ease { get; }` | The ease field. |
| `string Field { get; set; }` | The field field. |
| `ref Vec4 From { get; }` | The from field. |
| `ref bool FromCurrent { get; }` | The from_current field. |
| `ref TweenerLoop Loop { get; }` | The loop field. |
| `ref bool PlayOnStart { get; }` | The play_on_start field. |
| `ref bool Relative { get; }` | The relative field. |
| `ref int Repeats { get; }` | The repeats field. |
| `ref Vec4 To { get; }` | The to field. |

## TweenerEase

`enum TweenerEase` in `Devex`

The values of Tweener.ease.

| Value | Description |
| --- | --- |
| `Linear` |  |
| `InQuad` |  |
| `OutQuad` |  |
| `InOutQuad` |  |
| `InCubic` |  |
| `OutCubic` |  |
| `InOutCubic` |  |
| `InSine` |  |
| `OutSine` |  |
| `InOutSine` |  |
| `InExpo` |  |
| `OutExpo` |  |
| `InOutExpo` |  |
| `InBack` |  |
| `OutBack` |  |
| `InOutBack` |  |
| `InElastic` |  |
| `OutElastic` |  |
| `InOutElastic` |  |
| `InBounce` |  |
| `OutBounce` |  |
| `InOutBounce` |  |

## TweenerLoop

`enum TweenerLoop` in `Devex`

The values of Tweener.loop.

| Value | Description |
| --- | --- |
| `None` |  |
| `Restart` |  |
| `PingPong` |  |

## TwoBoneIk

`ref struct TwoBoneIk : IComponentView<TwoBoneIk>` in `Devex`

The TwoBoneIk component of an entity, read and written in place: `entity.Get<TwoBoneIk>()`.

| Member | Description |
| --- | --- |
| `Entity Middle { get; set; }` | The middle field. |
| `ref int Order { get; }` | The order field. |
| `Entity Pole { get; set; }` | The pole field. |
| `Entity Root { get; set; }` | The root field. |
| `Entity Target { get; set; }` | The target field. |
| `Entity Tip { get; set; }` | The tip field. |
| `ref float TipRotation { get; }` | The tip_rotation field. |
| `ref float Weight { get; }` | The weight field. |

## Ui

`static class Ui` in `Devex`

The interface of the game: the canvases of the scene, what the player clicked this frame, and where the focus sits for the keyboard and the pad.

| Member | Description |
| --- | --- |
| `static Entity Carried { get; }` | The drag source (UiDragSource) the pointer carries, or an invalid entity. |
| `static void ClosePopup(Entity popup)` | Closes a popup. Menus close by themselves; a modal stays until it is closed. |
| `static Entity ContextTarget { get; }` | The element whose UiContextMenu opened the last context menu, such as the row of a list, which the entries of the menu act on. |
| `static UiDrop? Dropped { get; }` | The last drop of this frame, or null when nothing was dropped. |
| `static Entity EditedField { get; }` | The field being typed into, or an invalid entity. |
| `static Entity Focused { get; set; }` | The button the keyboard and the pad act on, or an invalid entity. |
| `static Entity Hovered { get; }` | The button under the pointer, or an invalid entity. |
| `static bool IsPopupOpen(Entity popup)` | Whether a popup is open. |
| `static void OpenPopup(Entity popup)` | Opens a popup (UiPopup) where its anchors put it. |
| `static void OpenPopup(Entity popup, Vec2 at)` | Opens a popup with its top left corner at a point of the screen, in pixels. |
| `static int PlotValueAt(Entity plot)` | The value of a plot (UiPlot) the pointer is over, from 0: the bar under it, or the point of the line nearest across; -1 when the pointer is elsewhere. |
| `static bool PointerOverInterface { get; }` | Whether the pointer rests on the interface, which a game reads before acting on a click of its own. |
| `static void SetTextColors(Entity area, ReadOnlySpan<UiTextSpan> spans)` | Colours runs of the text of an area (UiTextArea): the words of a language, the names of a log. Positions count characters of its text, as `string.IndexOf` does; the letters out of every run keep the colour of the UiText. The runs stay until the next call and do not follow the text when it changes: a script gives them again then, for the lines in view (`Ui.VisibleTextLines`) when the text is long. |
| `static void SetTextHighlights(Entity area, ReadOnlySpan<UiTextSpan> highlights)` | Runs drawn behind the letters of an area, such as what a search found, which stay until the next call. |
| `static void SetTextMarks(Entity area, ReadOnlySpan<UiTextLineMark> marks)` | Lines an area marks at their left and underlines, such as an error, which stay until the next call. |
| `static bool WasCancelled()` | Whether the player asked to go back this frame: Escape, or the east button. |
| `static bool WasChanged(string action)` | Whether a slider carrying this action was moved, or a toggle carrying it turned over, during this frame. The value itself is read from the component of the element. |
| `static bool WasClicked(Entity entity)` | Whether that very button was clicked during this frame. |
| `static bool WasClicked(string action)` | Whether a button carrying this action was clicked during this frame. As many buttons as needed may share an action: any of them answers. |
| `static bool WasDoubleClicked(Entity entity)` | Whether that very button was clicked twice in a row, quickly, during this frame. |
| `static bool WasDoubleClicked(string action)` | Whether a button carrying this action was clicked twice in a row, quickly, during this frame. The second click also counts as a click. |
| `static bool WasDropped(Entity target)` | Whether something was dropped on that very target during this frame. |
| `static bool WasDropped(string action)` | Whether something was dropped during this frame on a drop target (UiDropTarget) carrying this action. What was dropped is in `Ui.Dropped`. |
| `static bool WasSubmitted(string action)` | Whether a field carrying this action was ended with Enter during this frame. What was typed is the text of the UiText of the field. |
| `static (int, int) VisibleTextLines(Entity area)` | The first line an area shows, from 0, and how many it shows: the ones worth colouring. Nothing before the area was first laid out. |

## UiBinding

`ref struct UiBinding : IComponentView<UiBinding>` in `Devex`

The UiBinding component of an entity, read and written in place: `entity.Get<UiBinding>()`.

| Member | Description |
| --- | --- |
| `string Component { get; set; }` | The component field. |
| `ref int Decimals { get; }` | The decimals field. |
| `string Field { get; set; }` | The field field. |
| `string Format { get; set; }` | The format field. |
| `Entity Source { get; set; }` | The source field. |

## UiButton

`ref struct UiButton : IComponentView<UiButton>` in `Devex`

The UiButton component of an entity, read and written in place: `entity.Get<UiButton>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 DisabledColor { get; }` | The disabled_color field. |
| `ref float FadeTime { get; }` | The fade_time field. |
| `ref Vec4 HoverColor { get; }` | The hover_color field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref Vec4 PressedColor { get; }` | The pressed_color field. |

## UiColorPicker

`ref struct UiColorPicker : IComponentView<UiColorPicker>` in `Devex`

The UiColorPicker component of an entity, read and written in place: `entity.Get<UiColorPicker>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref bool Alpha { get; }` | The alpha field. |
| `ref float BarSize { get; }` | The bar_size field. |
| `ref Vec4 Color { get; }` | The color field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref float Spacing { get; }` | The spacing field. |

## UiContextMenu

`ref struct UiContextMenu : IComponentView<UiContextMenu>` in `Devex`

The UiContextMenu component of an entity, read and written in place: `entity.Get<UiContextMenu>()`.

| Member | Description |
| --- | --- |
| `Entity Popup { get; set; }` | The popup field. |

## UiDragSource

`ref struct UiDragSource : IComponentView<UiDragSource>` in `Devex`

The UiDragSource component of an entity, read and written in place: `entity.Get<UiDragSource>()`.

| Member | Description |
| --- | --- |
| `string Data { get; set; }` | The data field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `string Label { get; set; }` | The label field. |
| `string Type { get; set; }` | The type field. |

## UiDrop

`struct UiDrop : IEquatable<UiDrop>` in `Devex`

What a drop target took: the drag source it came from, the target, the type and data of the source, and where it was let go in the target, from (0, 0) at its top left corner to (1, 1).

| Member | Description |
| --- | --- |
| `new UiDrop(Entity Source, Entity Target, string Type, string Data, Vec2 At)` |  |
| `Vec2 At { get; init; }` |  |
| `string Data { get; init; }` |  |
| `Entity Source { get; init; }` |  |
| `Entity Target { get; init; }` |  |
| `string Type { get; init; }` |  |

## UiDropTarget

`ref struct UiDropTarget : IComponentView<UiDropTarget>` in `Devex`

The UiDropTarget component of an entity, read and written in place: `entity.Get<UiDropTarget>()`.

| Member | Description |
| --- | --- |
| `NativeStringList Accepts { get; }` | The accepts field. |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 HighlightColor { get; }` | The highlight_color field. |

## UiDropdown

`ref struct UiDropdown : IComponentView<UiDropdown>` in `Devex`

The UiDropdown component of an entity, read and written in place: `entity.Get<UiDropdown>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 ArrowColor { get; }` | The arrow_color field. |
| `ref Vec4 HighlightColor { get; }` | The highlight_color field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref Vec4 ListColor { get; }` | The list_color field. |
| `ref Vec4 ListShadowColor { get; }` | The list_shadow_color field. |
| `ref float ListShadowSize { get; }` | The list_shadow_size field. |
| `NativeStringList Options { get; }` | The options field. |
| `string Placeholder { get; set; }` | The placeholder field. |
| `ref int Selected { get; }` | The selected field. |

## UiFoldout

`ref struct UiFoldout : IComponentView<UiFoldout>` in `Devex`

The UiFoldout component of an entity, read and written in place: `entity.Get<UiFoldout>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 ArrowColor { get; }` | The arrow_color field. |
| `Entity Content { get; set; }` | The content field. |
| `ref bool Expanded { get; }` | The expanded field. |
| `ref bool Interactable { get; }` | The interactable field. |

## UiImage

`ref struct UiImage : IComponentView<UiImage>` in `Devex`

The UiImage component of an entity, read and written in place: `entity.Get<UiImage>()`.

| Member | Description |
| --- | --- |
| `ref Vec4 Border { get; }` | The border field. |
| `ref Vec4 Color { get; }` | The color field. |
| `ref float CornerRadius { get; }` | The corner_radius field. |
| `ref Vec4 OutlineColor { get; }` | The outline_color field. |
| `ref float OutlineWidth { get; }` | The outline_width field. |
| `ref bool PreserveAspect { get; }` | The preserve_aspect field. |
| `ref bool RaycastTarget { get; }` | The raycast_target field. |
| `ref Vec4 ShadowColor { get; }` | The shadow_color field. |
| `ref Vec2 ShadowOffset { get; }` | The shadow_offset field. |
| `ref float ShadowSize { get; }` | The shadow_size field. |
| `ref AssetId Texture { get; }` | The texture field. |

## UiInput

`ref struct UiInput : IComponentView<UiInput>` in `Devex`

The UiInput component of an entity, read and written in place: `entity.Get<UiInput>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 CaretColor { get; }` | The caret_color field. |
| `ref Vec4 FocusColor { get; }` | The focus_color field. |
| `ref float FocusWidth { get; }` | The focus_width field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref uint MaxLength { get; }` | The max_length field. |
| `ref bool Multiline { get; }` | The multiline field. |
| `ref Vec2 Padding { get; }` | The padding field. |
| `ref bool Password { get; }` | The password field. |
| `string Placeholder { get; set; }` | The placeholder field. |
| `ref Vec4 PlaceholderColor { get; }` | The placeholder_color field. |
| `ref Vec4 SelectionColor { get; }` | The selection_color field. |

## UiLayout

`ref struct UiLayout : IComponentView<UiLayout>` in `Devex`

The UiLayout component of an entity, read and written in place: `entity.Get<UiLayout>()`.

| Member | Description |
| --- | --- |
| `ref UiLayoutAlign Align { get; }` | The align field. |
| `ref uint Columns { get; }` | The columns field. |
| `ref bool EqualSize { get; }` | The equal_size field. |
| `ref UiLayoutKind Kind { get; }` | The kind field. |
| `ref Vec4 Padding { get; }` | The padding field. |
| `ref float Spacing { get; }` | The spacing field. |

## UiLayoutAlign

`enum UiLayoutAlign` in `Devex`

The values of UiLayout.align.

| Value | Description |
| --- | --- |
| `Left` |  |
| `Center` |  |
| `Right` |  |

## UiLayoutKind

`enum UiLayoutKind` in `Devex`

The values of UiLayout.kind.

| Value | Description |
| --- | --- |
| `Row` |  |
| `Column` |  |
| `Grid` |  |

## UiLine

`ref struct UiLine : IComponentView<UiLine>` in `Devex`

The UiLine component of an entity, read and written in place: `entity.Get<UiLine>()`.

| Member | Description |
| --- | --- |
| `ref UiLineArrow Arrow { get; }` | The arrow field. |
| `ref float ArrowSize { get; }` | The arrow_size field. |
| `ref bool Closed { get; }` | The closed field. |
| `ref Vec4 Color { get; }` | The color field. |
| `NativeList<Vec2> Points { get; }` | The points field. |
| `ref float Width { get; }` | The width field. |

## UiLineArrow

`enum UiLineArrow` in `Devex`

The values of UiLine.arrow.

| Value | Description |
| --- | --- |
| `None` |  |
| `End` |  |
| `Middle` |  |

## UiNumberField

`ref struct UiNumberField : IComponentView<UiNumberField>` in `Devex`

The UiNumberField component of an entity, read and written in place: `entity.Get<UiNumberField>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref int Decimals { get; }` | The decimals field. |
| `ref float DragSpeed { get; }` | The drag_speed field. |
| `string Format { get; set; }` | The format field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref float MaxValue { get; }` | The max_value field. |
| `ref float MinValue { get; }` | The min_value field. |
| `ref float Step { get; }` | The step field. |
| `ref float Value { get; }` | The value field. |

## UiPlot

`ref struct UiPlot : IComponentView<UiPlot>` in `Devex`

The UiPlot component of an entity, read and written in place: `entity.Get<UiPlot>()`.

| Member | Description |
| --- | --- |
| `ref Vec4 BackColor { get; }` | The back_color field. |
| `NativeList<float> BackValues { get; }` | The back_values field. |
| `ref Vec4 Color { get; }` | The color field. |
| `NativeList<Vec4> Colors { get; }` | The colors field. |
| `ref Vec4 GuideColor { get; }` | The guide_color field. |
| `NativeList<float> Guides { get; }` | The guides field. |
| `ref Vec4 HighlightColor { get; }` | The highlight_color field. |
| `ref int Highlighted { get; }` | The highlighted field. |
| `ref UiPlotKind Kind { get; }` | The kind field. |
| `ref float LineWidth { get; }` | The line_width field. |
| `ref float Marker { get; }` | The marker field. |
| `ref Vec4 MarkerColor { get; }` | The marker_color field. |
| `ref float MaxValue { get; }` | The max_value field. |
| `ref float MinValue { get; }` | The min_value field. |
| `NativeList<float> Values { get; }` | The values field. |

## UiPlotKind

`enum UiPlotKind` in `Devex`

The values of UiPlot.kind.

| Value | Description |
| --- | --- |
| `Line` |  |
| `Bars` |  |
| `MirroredBars` |  |
| `Marks` |  |

## UiPopup

`ref struct UiPopup : IComponentView<UiPopup>` in `Devex`

The UiPopup component of an entity, read and written in place: `entity.Get<UiPopup>()`.

| Member | Description |
| --- | --- |
| `ref UiPopupKind Kind { get; }` | The kind field. |
| `ref Vec4 VeilColor { get; }` | The veil_color field. |

## UiPopupKind

`enum UiPopupKind` in `Devex`

The values of UiPopup.kind.

| Value | Description |
| --- | --- |
| `Menu` |  |
| `Modal` |  |

## UiRect

`ref struct UiRect : IComponentView<UiRect>` in `Devex`

The UiRect component of an entity, read and written in place: `entity.Get<UiRect>()`.

| Member | Description |
| --- | --- |
| `ref Vec2 AnchorMax { get; }` | The anchor_max field. |
| `ref Vec2 AnchorMin { get; }` | The anchor_min field. |
| `ref bool ClipChildren { get; }` | The clip_children field. |
| `ref Vec2 OffsetMax { get; }` | The offset_max field. |
| `ref Vec2 OffsetMin { get; }` | The offset_min field. |
| `ref float Opacity { get; }` | The opacity field. |
| `ref Vec2 Pivot { get; }` | The pivot field. |
| `ref float Rotation { get; }` | The rotation field. |
| `ref Vec2 Scale { get; }` | The scale field. |
| `string Style { get; set; }` | The style field. |
| `ref bool Visible { get; }` | The visible field. |

## UiScroll

`ref struct UiScroll : IComponentView<UiScroll>` in `Devex`

The UiScroll component of an entity, read and written in place: `entity.Get<UiScroll>()`.

| Member | Description |
| --- | --- |
| `ref bool Horizontal { get; }` | The horizontal field. |
| `ref Vec2 Offset { get; }` | The offset field. |
| `ref bool Scrollbar { get; }` | The scrollbar field. |
| `ref Vec4 ScrollbarColor { get; }` | The scrollbar_color field. |
| `ref float ScrollbarSize { get; }` | The scrollbar_size field. |
| `ref float Speed { get; }` | The speed field. |
| `ref bool Vertical { get; }` | The vertical field. |

## UiSlider

`ref struct UiSlider : IComponentView<UiSlider>` in `Devex`

The UiSlider component of an entity, read and written in place: `entity.Get<UiSlider>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 FillColor { get; }` | The fill_color field. |
| `ref Vec4 HandleColor { get; }` | The handle_color field. |
| `ref float HandleSize { get; }` | The handle_size field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref float KeyStep { get; }` | The key_step field. |
| `ref float MaxValue { get; }` | The max_value field. |
| `ref float MinValue { get; }` | The min_value field. |
| `ref float Step { get; }` | The step field. |
| `ref float Value { get; }` | The value field. |

## UiSplitter

`ref struct UiSplitter : IComponentView<UiSplitter>` in `Devex`

The UiSplitter component of an entity, read and written in place: `entity.Get<UiSplitter>()`.

| Member | Description |
| --- | --- |
| `ref Vec4 BarColor { get; }` | The bar_color field. |
| `ref float BarSize { get; }` | The bar_size field. |
| `ref Vec4 HoverColor { get; }` | The hover_color field. |
| `ref float MinSize { get; }` | The min_size field. |
| `ref float Position { get; }` | The position field. |
| `ref bool Vertical { get; }` | The vertical field. |

## UiTable

`ref struct UiTable : IComponentView<UiTable>` in `Devex`

The UiTable component of an entity, read and written in place: `entity.Get<UiTable>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 ArrowColor { get; }` | The arrow_color field. |
| `NativeList<float> Columns { get; }` | The columns field. |
| `ref bool Resizable { get; }` | The resizable field. |
| `ref bool SortAscending { get; }` | The sort_ascending field. |
| `ref int SortColumn { get; }` | The sort_column field. |

## UiTableRow

`ref struct UiTableRow : IComponentView<UiTableRow>` in `Devex`

The UiTableRow component of an entity, read and written in place: `entity.Get<UiTableRow>()`.

| Member | Description |
| --- | --- |
| `ref bool Header { get; }` | The header field. |

## UiText

`ref struct UiText : IComponentView<UiText>` in `Devex`

The UiText component of an entity, read and written in place: `entity.Get<UiText>()`.

| Member | Description |
| --- | --- |
| `ref UiTextAlign Align { get; }` | The align field. |
| `ref Vec4 Color { get; }` | The color field. |
| `ref AssetId Font { get; }` | The font field. |
| `NativeList<AssetId> Icons { get; }` | The icons field. |
| `ref float LineSpacing { get; }` | The line_spacing field. |
| `ref Vec4 OutlineColor { get; }` | The outline_color field. |
| `ref float OutlineWidth { get; }` | The outline_width field. |
| `ref bool RaycastTarget { get; }` | The raycast_target field. |
| `ref bool Rich { get; }` | The rich field. |
| `ref float Size { get; }` | The size field. |
| `string Text { get; set; }` | The text field. |
| `ref bool Translate { get; }` | The translate field. |
| `ref UiTextVerticalAlign VerticalAlign { get; }` | The vertical_align field. |
| `ref bool Wrap { get; }` | The wrap field. |

## UiTextAlign

`enum UiTextAlign` in `Devex`

The values of UiText.align.

| Value | Description |
| --- | --- |
| `Left` |  |
| `Center` |  |
| `Right` |  |

## UiTextArea

`ref struct UiTextArea : IComponentView<UiTextArea>` in `Devex`

The UiTextArea component of an entity, read and written in place: `entity.Get<UiTextArea>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref bool AutoIndent { get; }` | The auto_indent field. |
| `ref Vec4 CaretColor { get; }` | The caret_color field. |
| `ref Vec4 CurrentLineColor { get; }` | The current_line_color field. |
| `ref bool Folding { get; }` | The folding field. |
| `string IndentAfter { get; set; }` | The indent_after field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref Vec4 LineNumberColor { get; }` | The line_number_color field. |
| `ref bool LineNumbers { get; }` | The line_numbers field. |
| `ref Vec2 Padding { get; }` | The padding field. |
| `ref bool ReadOnly { get; }` | The read_only field. |
| `ref Vec2 Scroll { get; }` | The scroll field. |
| `ref Vec4 ScrollbarColor { get; }` | The scrollbar_color field. |
| `ref float ScrollbarSize { get; }` | The scrollbar_size field. |
| `ref Vec4 SelectionColor { get; }` | The selection_color field. |
| `ref int TabSize { get; }` | The tab_size field. |
| `ref bool Wrap { get; }` | The wrap field. |

## UiTextLineMark

`struct UiTextLineMark : IEquatable<UiTextLineMark>` in `Devex`

A line of an area, from 0, and the colour it is marked in.

| Member | Description |
| --- | --- |
| `new UiTextLineMark(int Line, Vec4 Color)` |  |
| `Vec4 Color { get; init; }` |  |
| `int Line { get; init; }` |  |

## UiTextSpan

`struct UiTextSpan : IEquatable<UiTextSpan>` in `Devex`

A run of the text of an area, from `Start` up to `End` in characters of its text, and its colour, as the colours of the UiText are given.

| Member | Description |
| --- | --- |
| `new UiTextSpan(int Start, int End, Vec4 Color)` |  |
| `Vec4 Color { get; init; }` |  |
| `int End { get; init; }` |  |
| `int Start { get; init; }` |  |

## UiTextVerticalAlign

`enum UiTextVerticalAlign` in `Devex`

The values of UiText.vertical_align.

| Value | Description |
| --- | --- |
| `Top` |  |
| `Middle` |  |
| `Bottom` |  |

## UiToggle

`ref struct UiToggle : IComponentView<UiToggle>` in `Devex`

The UiToggle component of an entity, read and written in place: `entity.Get<UiToggle>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 CheckColor { get; }` | The check_color field. |
| `ref float CheckSize { get; }` | The check_size field. |
| `ref bool Interactable { get; }` | The interactable field. |
| `ref Vec4 MarkColor { get; }` | The mark_color field. |
| `ref bool Value { get; }` | The value field. |

## UiTooltip

`ref struct UiTooltip : IComponentView<UiTooltip>` in `Devex`

The UiTooltip component of an entity, read and written in place: `entity.Get<UiTooltip>()`.

| Member | Description |
| --- | --- |
| `ref float Delay { get; }` | The delay field. |
| `string Text { get; set; }` | The text field. |

## UiTouchButton

`ref struct UiTouchButton : IComponentView<UiTouchButton>` in `Devex`

The UiTouchButton component of an entity, read and written in place: `entity.Get<UiTouchButton>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref bool Held { get; }` | The held field. |
| `ref Vec4 PressedTint { get; }` | The pressed_tint field. |
| `ref bool TouchScreenOnly { get; }` | The touch_screen_only field. |

## UiTouchStick

`ref struct UiTouchStick : IComponentView<UiTouchStick>` in `Devex`

The UiTouchStick component of an entity, read and written in place: `entity.Get<UiTouchStick>()`.

| Member | Description |
| --- | --- |
| `string Action { get; set; }` | The action field. |
| `ref Vec4 BaseColor { get; }` | The base_color field. |
| `ref float DeadZone { get; }` | The dead_zone field. |
| `ref Vec2 Knob { get; }` | The knob field. |
| `ref Vec4 KnobColor { get; }` | The knob_color field. |
| `ref float KnobSize { get; }` | The knob_size field. |
| `ref bool TouchScreenOnly { get; }` | The touch_screen_only field. |

## UiVirtualList

`ref struct UiVirtualList : IComponentView<UiVirtualList>` in `Devex`

The UiVirtualList component of an entity, read and written in place: `entity.Get<UiVirtualList>()`.

| Member | Description |
| --- | --- |
| `ref uint First { get; }` | The first field. |
| `ref uint ItemCount { get; }` | The item_count field. |
| `ref float ItemSize { get; }` | The item_size field. |

## Uuid

`struct Uuid : IEquatable<Uuid>` in `Devex`

A 128-bit identifier, written as "6f1c2a9e-3b7d-4e21-9a55-0c8d7e4f1b23", as the engine names entities and assets.

| Member | Description |
| --- | --- |
| `new Uuid(ulong first, ulong second)` |  |
| `bool Equals(Uuid other)` |  |
| `override bool Equals(object other)` |  |
| `override int GetHashCode()` |  |
| `bool IsNil { get; }` |  |
| `static Uuid Nil { get; }` |  |
| `static Uuid? Parse(string text)` | Reads the canonical 36-character form; null when the text is not one. |
| `override string ToString()` |  |
| `static bool op_Equality(Uuid left, Uuid right)` |  |
| `static bool op_Inequality(Uuid left, Uuid right)` |  |

## Vec2

`struct Vec2` in `Devex`

Two floats, laid out like the engine's math::Vec2.

| Member | Description |
| --- | --- |
| `new Vec2(float x, float y)` |  |
| `override string ToString()` |  |
| `float X` |  |
| `float Y` |  |
| `static Vec2 op_Addition(Vec2 left, Vec2 right)` |  |
| `static Vec2 op_Multiply(Vec2 value, float scale)` |  |
| `static Vec2 op_Subtraction(Vec2 left, Vec2 right)` |  |

## Vec3

`struct Vec3` in `Devex`

Three floats, laid out like the engine's math::Vec3. Y is up, -Z is forward.

| Member | Description |
| --- | --- |
| `new Vec3(float x, float y, float z)` |  |
| `static Vec3 Cross(Vec3 left, Vec3 right)` |  |
| `static float Dot(Vec3 left, Vec3 right)` |  |
| `static readonly Vec3 Forward` |  |
| `float Length { get; }` |  |
| `Vec3 Normalized { get; }` |  |
| `static readonly Vec3 One` |  |
| `static readonly Vec3 Right` |  |
| `override string ToString()` |  |
| `static readonly Vec3 Up` |  |
| `float X` |  |
| `float Y` |  |
| `float Z` |  |
| `static readonly Vec3 Zero` |  |
| `static Vec3 op_Addition(Vec3 left, Vec3 right)` |  |
| `static Vec3 op_Multiply(Vec3 value, float scale)` |  |
| `static Vec3 op_Multiply(float scale, Vec3 value)` |  |
| `static Vec3 op_Subtraction(Vec3 left, Vec3 right)` |  |
| `static Vec3 op_UnaryNegation(Vec3 value)` |  |

## Vec4

`struct Vec4` in `Devex`

Four floats, laid out like the engine's math::Vec4.

| Member | Description |
| --- | --- |
| `new Vec4(float x, float y, float z, float w)` |  |
| `override string ToString()` |  |
| `float W` |  |
| `float X` |  |
| `float Y` |  |
| `float Z` |  |

## VolumetricFog

`ref struct VolumetricFog : IComponentView<VolumetricFog>` in `Devex`

The VolumetricFog component of an entity, read and written in place: `entity.Get<VolumetricFog>()`.

| Member | Description |
| --- | --- |
| `ref Vec3 Albedo { get; }` | The albedo field. |
| `ref float AmbientInject { get; }` | The ambient_inject field. |
| `ref float Anisotropy { get; }` | The anisotropy field. |
| `ref float Density { get; }` | The density field. |
| `ref float DetailSpread { get; }` | The detail_spread field. |
| `ref Vec3 Emission { get; }` | The emission field. |
| `ref float EmissionEnergy { get; }` | The emission_energy field. |
| `ref float Length { get; }` | The length field. |
| `ref float SkyAffect { get; }` | The sky_affect field. |
| `ref float TemporalAmount { get; }` | The temporal_amount field. |
| `ref bool TemporalReprojection { get; }` | The temporal_reprojection field. |

## Wait

`static class Wait` in `Devex`

The waits of coroutines, which any async method of the game may await too: it then goes on in the Update of the frame the wait ends in.

| Member | Description |
| --- | --- |
| `static WaitAwaiter NextFrame()` | The next frame. |
| `static WaitAwaiter Seconds(float seconds)` | Seconds of game time. |
| `static WaitAwaiter Until(Func<bool> condition)` | Until the condition holds, asked once per frame. |
| `static WaitAwaiter While(Func<bool> condition)` | As long as the condition holds, asked once per frame. |

## WaitAwaiter

`struct WaitAwaiter : ICriticalNotifyCompletion, INotifyCompletion` in `Devex`

What awaiting a wait or a tween gives.

| Member | Description |
| --- | --- |
| `WaitAwaiter GetAwaiter()` |  |
| `void GetResult()` |  |
| `bool IsCompleted { get; }` |  |
| `void OnCompleted(Action continuation)` |  |
| `void UnsafeOnCompleted(Action continuation)` |  |

## WasNamedAttribute

`class WasNamedAttribute : Attribute` in `Devex`

The names a component or a field had: scenes and saves that still say so read into it, and are written under its new name when they are saved. Without it, a field that is renamed loses what scenes held for it.

| Member | Description |
| --- | --- |
| `new WasNamedAttribute(params string[] names)` |  |
| `string[] Names { get; }` | The names it had. |

## WindowMode

`enum WindowMode` in `Devex`

What the player chose, kept from one game to the next in the folder of the player: the volumes, the window, and the values the game keeps by name, such as a language or the sensitivity of the mouse. The engine applies the volumes at once, full screen outside the editor, and vertical sync from the next launch.

| Value | Description |
| --- | --- |
| `Windowed` | With its frame, at its size. |
| `Borderless` | No frame, over the whole display at the resolution of the desktop: other windows are a click away. |
| `Fullscreen` | The display to itself. Going back to the desktop takes a moment. |

## YSort

`ref struct YSort : IComponentView<YSort>` in `Devex`

The YSort component of an entity, read and written in place: `entity.Get<YSort>()`.

| Member | Description |
| --- | --- |
| `ref bool Enabled { get; }` | The enabled field. |
| `ref int Order { get; }` | The order field. |
