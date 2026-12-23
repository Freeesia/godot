# Fyvem のビルド

配布する成果物は `.github/workflows/fyvem-build.yml` だけで作る。手元のビルドは、エンジンを改修する開発者が改修中に使う。必要なツール（Python、SCons、コンパイラー、.NET SDK）は Godot の文書に従って自分で入れる。

- [Compiling for Windows](https://docs.godotengine.org/en/stable/engine_details/development/compiling/compiling_for_windows.html)
- [Compiling for Linux, *BSD](https://docs.godotengine.org/en/stable/engine_details/development/compiling/compiling_for_linuxbsd.html)
- [Compiling with .NET](https://docs.godotengine.org/en/stable/engine_details/development/compiling/compiling_with_dotnet.html)
- [Tracy](https://docs.godotengine.org/en/stable/engine_details/development/profiling/tracy.html)

## Fyvem の指定

すべてのビルドに `module_mono_enabled=yes production=yes arch=x86_64` を付ける。版は環境変数で付ける。

| 環境変数 | 値 |
|---|---|
| `GODOT_VERSION_STATUS` | `fyvem<n>`（タグ `<上流の版>-fyvem.<n>` の `n`。手元・PR は `fyvem0`） |
| `BUILD_NAME` | `fyvem` |

| 成果物 | 追加の指定 |
|---|---|
| エディター | `target=editor` |
| テンプレート・リリース | `target=template_release debug_symbols=yes separate_debug_symbols=yes` |
| テンプレート・デバッグ | `target=template_debug` |
| 計測用テンプレート（Windows） | `target=template_release debug_symbols=yes profiler=tracy profiler_path=<Tracy v0.13.0 のソース> "cppdefines=TRACY_ONLY_LOCALHOST TRACY_NO_BROADCAST"` |

計測用テンプレートの Tracy は、ローカルホスト（127.0.0.1）だけで待ち受け、UDP の放送を出さない。起動ごとに Windows のファイアウォールの確認を出さないため。

Windows は MSVC で、`d3d12=yes angle=yes accesskit=yes` を付ける（依存は `misc/scripts/install_d3d12_sdk_windows.py`・`install_angle.py`・`install_accesskit.py` で取得する）。Linux は `accesskit=yes`。

エディターのビルドの後に、glue の生成と C# のライブラリ・パッケージのビルドを行う。

```
<エディター> --headless --generate-mono-glue modules/mono/glue
python modules/mono/build_scripts/build_assemblies.py --godot-output-dir=./bin --godot-platform=<windows|linuxbsd> --push-nupkgs-local <フォルダー>
```

できたエディター・パッケージを Fyvem のリポジトリで使うときは、Fyvem の取得コマンドに出力先を渡す（Fyvem の `docs/architecture/engine-fork.md`）。

## リリース

`fyvem/<小版>` の上に `<上流の版>-fyvem.<n>` のタグ（例: `4.8-fyvem.1`）を push すると、すべての成果物を SCons のキャッシュを使わずにビルドし、下書きのリリースを作る。中身を確かめてから公開する。
