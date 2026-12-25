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
| acceleration-structures | レイの加速構造を、まとめて作る・更新する・圧縮する・GPU の配置の一覧から作る。メッシュの頂点と索引を入力に使えるようにする | Freeesia/Fyvem#486 | まとめた作成・更新・作業用メモリの共有は [NVIDIA-RTX/godot](https://github.com/NVIDIA-RTX/godot) の `nvidia-pt-dlss-dev`（`1dd330f7a56c`、MIT）を基に変更。ほかは自作 | `servers/rendering/rendering_device.cpp`、`servers/rendering/rendering_device_graph.cpp`、`drivers/vulkan/rendering_device_driver_vulkan.cpp`、`servers/rendering/renderer_rd/storage_rd/mesh_storage.cpp` | 有効 |
