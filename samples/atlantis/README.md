# Atlantis

GLUT のデモ「atlantis」（Mark J. Kilgard / Silicon Graphics, Inc.）を ocf-engine に移植したサンプル。
サメ4匹、イルカ1頭、クジラの親子が泳ぐ。

```sh
cmake --build build --target atlantis
./build/samples/atlantis/ocf_atlantis
```

| 操作 | 動作 |
| --- | --- |
| 右クリック / Esc | マウスによる視点操作の切り替え / 解除 |
| WASD, E/Q | カメラの移動、上昇/下降 |
| Space | 停止中に1ステップ進める |

## 構成

- `FishSimulation`: 遊泳と体の動き。原作の1フレームを1ステップとし、描画時はステップ間を補間する
- `FishRenderer`: GPUリソースと描画用コンポーネント。体の変形は `assets/shaders/atlantis.vert` で行う
- `FishMeshData.cpp`: 原作のソースから生成したモデルデータ

モデルデータとシェーダーの再生成:

```sh
python3 samples/atlantis/convert_models.py <原作のディレクトリ> samples/atlantis/FishMeshData.cpp
glslangValidator -V assets/shaders/atlantis.vert -o assets/shaders/atlantis.vert.spv
glslangValidator -V assets/shaders/atlantis.frag -o assets/shaders/atlantis.frag.spv
```

## 原作との違い

- 原作は `glFrontFace(GL_CW)` のため体の外側がカリングされ、内側の面が見えている。ここでは外側を描く
- 原作は拡大した法線を正規化しないためクジラが暗い。ここでは正規化する
- ライティングは頂点単位ではなくピクセル単位
- 速度はフレームレートに依存しない（既定は毎秒30ステップ）

## ライセンス

`FishMeshData.cpp` と `FishSimulation.cpp` は原作に由来する。各ファイル先頭の著作権表示と許諾文を残すこと。
