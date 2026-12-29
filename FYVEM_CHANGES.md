# Fyvem の変更の一覧

このブランチは [godotengine/godot](https://github.com/godotengine/godot) を [Fyvem](https://github.com/Freeesia/Fyvem) 向けに改修するフォークである。設計は Fyvem の `docs/architecture/engine-fork.md` にある。

- 1つの変更につき1行で書く。上流を取り込むときはこの表で、上流に入った変更を外す。
- コミットは件名の先頭に `[Fyvem]` を付け、本文の末尾に `Fyvem-Change: <ID>` を書く。上流のコミットを取り込む場合は `git cherry-pick -x` を使う。
- 全体の差分は `git diff 4.8-stable...fyvem/4.8` で確かめる。この表と合わない場合はレビューで直す。
- Fyvem 専用のファイル（`FYVEM_CHANGES.md`、`FYVEM_BUILD.md`、`.github/workflows/fyvem-*.yml`）は、エンジンの変更ではないためこの表に書かない。

描画スレッド、描画の計測、環境光を後から足す描画の変更（順に積んでマージしたもの）:

| ID | 目的 | Fyvem の Issue/PR | 取り込み元 | 主に触るファイル | 状態 |
|---|---|---|---|---|---|
| rd-owner-shutdown | 描画スレッドの終了後に、RenderingDevice の持ち主をメインに戻す（終了時の `finalize` のエラー） | Freeesia/Fyvem#104 | 上流 godotengine/godot#126350（3ae9e4dd27、Trevor Davenport、MIT、4.9） | `servers/rendering/rendering_server_default.cpp` | 有効（4.9 に移るときに外す） |
| material-free-lock | マテリアルの解放で、更新の一覧を排他の中で外す（一覧の破壊と描画スレッドの停止） | Freeesia/Fyvem#104 | 上流 godotengine/godot#126394（adf7ee7af1、Trevor Davenport、MIT、4.9） | `servers/rendering/renderer_rd/storage_rd/material_storage.cpp` | 有効（4.9 に移るときに外す） |
| render-tick-queue | `RenderingServer` の `tick` と `pre_draw` を描画スレッドで動かす（物理の補間が MultiMesh のバッファーを書くときの競合） | Freeesia/Fyvem#104 | 上流 godotengine/godot#125355（79fe09231b、Ryan McClelland、MIT、4.9） | `servers/rendering/rendering_server_default.cpp`・`.h` | 有効（4.9 に移るときに外す） |
| cull-chunks | カリングを、スレッドの数の 4 倍に分けて配る | Freeesia/Fyvem#104 | 上流 godotengine/godot#126477（ae50498937、Arseny Kapoulkine、MIT、4.9） | `servers/rendering/renderer_scene_cull.cpp` | 有効（4.9 に移るときに外す） |
| render-own-thread | 描画のループを、ワーカーのタスクでなく専用のスレッドで動かす。描画のスレッドはサーバーのポンプでなくなり、pump-skip-low-priority の対象は物理だけになる | Freeesia/Fyvem#104 | 上流 godotengine/godot#126599（dbf05393ea、Skyth、MIT、4.9） | `servers/rendering/rendering_server_default.cpp`・`.h`、`core/templates/command_queue_mt.h`、`core/object/worker_thread_pool.cpp` | 有効（4.9 に移るときに外す） |
| texture-update-snapshot | `texture_2d_update` を描画スレッドへ積むときに画像の中身を写しておく（文字の絵の更新の競合） | Freeesia/Fyvem#104 | 上流 godotengine/godot#125324（4c656b5a58、aberguecio、MIT、2026-12-24 の時点で未マージ） | `servers/rendering/rendering_server_default.h` | 有効（4.9 に移るときに、上流に入っていれば外す） |
| dependency-unlink-release | 描画の依存の一覧を、リリースのビルドでも両側から外す（解放し忘れがあるときの、終了時の解放済みメモリーの書き込み） | Freeesia/Fyvem#104 | 上流 godotengine/godot#125562（85af49916e、Claire Blackshaw、MIT、4.9） | `servers/rendering/storage/utilities.cpp` | 有効（4.9 に移るときに外す） |
| render-exit-order | 終了時、スクリプトの言語の後始末の前に描画スレッドを待つ（render-own-thread で描画がワーカーから外れたため、描画中のまま後始末が始まり、終了しないことがある） | Freeesia/Fyvem#104 | 自作 | `main/main.cpp` | 有効（4.9 に移るときに、上流で直っていなければ残す） |
| render-timings | 描画の CPU の時間、GPU を待った時間、パスごとの GPU の時間、描画サーバーの同期の回数を、フレームの番号と一緒に、描画スレッドを待たずに読めるようにする（`RenderingServer.get_rendering_info` の項目と `get_frame_profile`）。GPU の時間の番号が、測ったフレームと違っていた点も直す | Freeesia/Fyvem#104 | 自作 | `servers/rendering/rendering_server_default.*`、`servers/rendering/rendering_server.*`、`servers/rendering/rendering_server_enums.h`、`servers/rendering/rendering_device.*`、`servers/debugger/servers_debugger.cpp`、`doc/classes/RenderingServer.xml` | 有効 |
| deferred-ambient | 不透明のパスから環境光と反射を外し、素材の値を書き出して、`CompositorEffect` が後から足せるようにする。このとき SSAO と SSR を不透明の後で動かし、SSR は同じフレームの色を読む。接地影だけのときに、法線の前段を動かさない。空の放射の画像と、反射の強さの表（DFG）を `RenderingServer` から読めるようにする | Freeesia/Fyvem#481 | 自作 | `servers/rendering/renderer_rd/forward_clustered/`、`servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered.glsl`、`scene/resources/compositor.*`、`servers/rendering/rendering_server*.*`、`doc/classes/CompositorEffect.xml`、`doc/classes/RenderingServer.xml` | 有効 |
| irradiance-probes | 半透明など、環境光を自分で計算する材質が、クライアントの作ったプローブの光を読めるようにする（`RenderingServer.environment_set_irradiance_probes`）。範囲の外では空を読む | Freeesia/Fyvem#483 | 自作 | `servers/rendering/renderer_rd/shaders/forward_clustered/irradiance_probes_inc.glsl`、`servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered*.glsl`、`servers/rendering/renderer_rd/forward_clustered/render_forward_clustered.cpp`、`servers/rendering/storage/environment_storage.*`、`servers/rendering/rendering_server*.*`、`doc/classes/RenderingServer.xml` | 有効 |
| temporal-history | TAA と FSR 2 が前のフレームの絵を捨てる合図を 1 つにまとめる（`RenderingServer.viewport_reset_history`。カメラが別のものに替わったときは自動）。止まった物と空の動きのベクトルを、深度とカメラから埋める。TAA は、動く物が離れた所の古い色を早く捨て、履歴の画像を減らす。FSR 2 が反射のマスクを受け取る | Freeesia/Fyvem#482 | 自作 | `servers/rendering/renderer_viewport.*`、`servers/rendering/renderer_scene_cull.cpp`、`servers/rendering/renderer_rd/forward_clustered/render_forward_clustered.*`、`servers/rendering/renderer_rd/effects/taa.*`、`servers/rendering/renderer_rd/effects/fsr2.*`、`servers/rendering/renderer_rd/shaders/effects/taa_resolve.glsl`、`servers/rendering/rendering_server*.*`、`doc/classes/` | 有効 |

そのほかの変更:

| ID | 目的 | Fyvem の Issue/PR | 取り込み元 | 主に触るファイル | 状態 |
|---|---|---|---|---|---|
| csharp-call-error-name | C# からの呼び出しが失敗したときに、エラー文を作るために借りた名前と Callable を解放しない（ヒープの破損で落ちる） | Freeesia/Fyvem#405 | 自作 | `modules/mono/glue/GodotSharp/GodotSharp/Core/NativeInterop/ExceptionUtils.cs` | 有効 |
| occluder-rid-threads | 読み込みのスレッドで作られる Occluder3D の RID の確保・初期化を競合させない（RaycastOcclusionCull の occluder_owner をスレッド安全にする） | Freeesia/Fyvem#11 | 自作 | `modules/raycast/raycast_occlusion_cull.h` | 有効 |
| wasapi-input-switch | Windows で入力デバイスを開けなかった後に、別の入力デバイスを選ぶと開けるようにする | Freeesia/Fyvem#221 | 自作（上流の Issue は godotengine/godot#75603） | `drivers/wasapi/audio_driver_wasapi.cpp`、`drivers/wasapi/audio_driver_wasapi.h` | 有効 |
| sdl-joypad-thread | Windows で SDL のゲームパッドの処理（機器の変化の確認を含む）を専用のスレッドで行い、メインのループを止めない | Freeesia/Fyvem#158 | 自作 | `drivers/sdl/joypad_sdl.cpp`、`drivers/sdl/joypad_sdl.h` | 有効 |
| reflection-atlas-clear | ReflectionProbe が画面に入った直後の数フレームの乱れをなくす。映り込みの画像を作るときに黒で消去し、何も描かない箱（Interior が真で Cull Mask が 0）には画像の枠を割り当てず、最初のフレームから黒の映り込みとして使う | Freeesia/Fyvem#11 | 自作（上流 godotengine/godot#53530 は未修正） | `servers/rendering/renderer_rd/storage_rd/light_storage.cpp`、`servers/rendering/renderer_rd/storage_rd/light_storage.h` | 有効 |
| jolt-concave-load-build | 三角形の衝突形状（JoltConcavePolygonShape3D）を、データを設定したスレッド（リソースの読み込みのスレッド）で組み立て、物理のスレッドではできた形状を受け取るだけにする。メインのスレッドで設定したデータはこれまでどおり物理のスレッドで組み立てる | Freeesia/Fyvem#143 | 自作 | `servers/physics_3d/physics_server_3d.h`・`physics_server_3d_wrap_mt.h`、`modules/jolt_physics/jolt_physics_server_3d.*`・`shapes/jolt_shape_3d.*`・`shapes/jolt_concave_polygon_shape_3d.*` | 有効 |
| pump-skip-low-priority | サーバーのポンプ（物理・描画のスレッド）とその中で入れ子に実行するタスクは、待ちの間に優先度の低いタスク（リソースの読み込み等）を実行せず、ポンプを持たないスレッドに知らせる。列の先頭が取れないタスクでも、後ろから取れるタスクを探す | Freeesia/Fyvem#143 | 自作 | `core/object/worker_thread_pool.*` | 有効 |
| csharp-binding-race | C# の入れ物のファイナライザー・破棄と、別のスレッドでの参照カウントの変更を競合させない（Handle is not initialized） | Freeesia/Fyvem#144 | 自作 | `modules/mono/csharp_script.cpp`、`modules/mono/csharp_script.h`、`modules/mono/glue/runtime_interop.cpp`、`modules/mono/mono_gd/gd_mono_cache.*`、`modules/mono/glue/GodotSharp/GodotSharp/Core/Bridge/`、`modules/mono/glue/GodotSharp/GodotSharp/Core/NativeInterop/` | 有効 |
| mesh-surface-compression | 圧縮されたメッシュの頂点と UV を元に戻す値（面ごとの範囲と UV の倍率）を、CPU へ頂点を読み戻さずに返す | Freeesia/Fyvem#487 | 自作 | `servers/rendering/renderer_rd/storage_rd/mesh_storage.cpp`、`drivers/gles3/storage/mesh_storage.cpp` | 有効 |
| audio-playback-exit-leak | 終了時に鳴っている音の再生と音源を解放する（ObjectDB の警告） | Freeesia/Fyvem#182 | 上流 godotengine/godot#122742（dfbb674fa5、4.9） | `servers/audio/audio_server.cpp` | 有効（4.9 に移るときに外す） |
| instance-vertex-buffer | 骨で変形した後の頂点バッファーを返し、カメラに写らない人も変形させる（レイの加速構造で、描画の変形の結果を使い回す） | Freeesia/Fyvem#490 | 自作 | `servers/rendering/renderer_scene_cull.cpp`、`servers/rendering/renderer_rd/storage_rd/mesh_storage.cpp` | 有効 |
| object-teardown-race | シグナルでつながったオブジェクトを別々のスレッドが同時に破棄しても、解放済みの相手を触らない（`~Object` の接続の片付けを 1 つずつ行う）。ノードにも、接続の一覧を守る排他を持たせる | Freeesia/Fyvem#192 | 自作 | `core/object/object.cpp`、`core/object/object.h`、`scene/main/node.h` | 有効（4.9 に移るときに見直す: ノードの排他は godotengine/godot#119985 で全オブジェクトに入ったため外す。`~Object` の片付けは、上流で直っていなければ `_control_mutex` に合わせて残す） |
| texture-rd-main-thread | `Texture2DRD`・`TextureLayeredRD`・`Texture3DRD` の変更の通知と大きさの更新を、描画スレッドの上でなくメインスレッドで行う（描画スレッドを分けると、使っているノードの描き直しが断られていた） | Freeesia/Fyvem#481 | 自作 | `scene/resources/texture_rd.cpp`、`scene/resources/texture_rd.h` | 有効 |
| no-mapped-upload-discrete | 単体の GPU では、読み込みのスレッドが作るバッファーを、CPU から直接書ける VRAM ではなく転送ワーカーで通常の VRAM に置く。CPU から書ける VRAM の新しい塊を取ると、GPU 全体が 64 MiB で約 25 ms 止まるため | Freeesia/Fyvem#11 | 自作（上流 godotengine/godot#120088 の、単体の GPU の部分を戻す） | `servers/rendering/rendering_device.cpp`、`servers/rendering/rendering_device.h` | 有効 |
| shader-placeholder-leak | まだ使わない組のシェーダーに仮の RID を作るとき、無効な変種を飛ばす（後で組を有効にしてキャッシュから読むと、解放されずに失われ、終了のときに漏れの警告が出ていた） | Freeesia/Fyvem#481 | 自作 | `servers/rendering/renderer_rd/shader_rd.cpp` | 有効 |
| editor-help-exit | エディターが、ヘルプの生成の予約を残したまま終わるときに落ちないようにする | Freeesia/Fyvem#111 | 上流 godotengine/godot#126531（d245eabd1c、4.9） | `editor/doc/editor_help.cpp`、`editor/doc/editor_help.h`、`editor/file_system/editor_file_system.cpp` | 有効（4.9 に移るときに外す） |
| crash-handler-stack | Linux の .NET 版で、SIGSEGV で落ちたときも異常終了の表示を出す（.NET の小さい代替スタックで呼ばれたら、大きいスタックへ移って表示する） | Freeesia/Fyvem#111 | 自作 | `platform/linuxbsd/crash_handler_linuxbsd.cpp` | 有効 |
