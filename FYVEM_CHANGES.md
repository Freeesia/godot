# Fyvem の変更の一覧

このブランチは [godotengine/godot](https://github.com/godotengine/godot) を [Fyvem](https://github.com/Freeesia/Fyvem) 向けに改修するフォークである。設計は Fyvem の `docs/architecture/engine-fork.md` にある。

- 1つの変更につき1行で書く。上流を取り込むときはこの表で、上流に入った変更を外す。
- コミットは件名の先頭に `[Fyvem]` を付け、本文の末尾に `Fyvem-Change: <ID>` を書く。上流のコミットを取り込む場合は `git cherry-pick -x` を使う。
- 全体の差分は `git diff 4.8-stable...fyvem/4.8` で確かめる。この表と合わない場合はレビューで直す。
- Fyvem 専用のファイル（`FYVEM_CHANGES.md`、`FYVEM_BUILD.md`、`.github/workflows/fyvem-*.yml`）は、エンジンの変更ではないためこの表に書かない。

| ID | 目的 | Fyvem の Issue/PR | 取り込み元 | 主に触るファイル | 状態 |
|---|---|---|---|---|---|
| occluder-rid-threads | 読み込みのスレッドで作られる Occluder3D の RID の確保・初期化を競合させない（RaycastOcclusionCull の occluder_owner をスレッド安全にする） | Freeesia/Fyvem#11 | 自作 | `modules/raycast/raycast_occlusion_cull.h` | 有効 |
| sdl-joypad-thread | Windows で SDL のゲームパッドの処理（機器の変化の確認を含む）を専用のスレッドで行い、メインのループを止めない | Freeesia/Fyvem#158 | 自作 | `drivers/sdl/joypad_sdl.cpp`、`drivers/sdl/joypad_sdl.h` | 有効 |
| csharp-binding-race | C# の入れ物のファイナライザー・破棄と、別のスレッドでの参照カウントの変更を競合させない（Handle is not initialized） | Freeesia/Fyvem#144 | 自作 | `modules/mono/csharp_script.cpp`、`modules/mono/csharp_script.h`、`modules/mono/glue/runtime_interop.cpp`、`modules/mono/mono_gd/gd_mono_cache.*`、`modules/mono/glue/GodotSharp/GodotSharp/Core/Bridge/`、`modules/mono/glue/GodotSharp/GodotSharp/Core/NativeInterop/` | 有効 |
