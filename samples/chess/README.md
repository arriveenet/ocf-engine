# Chess

GLUT のデモ「chess」（Henk Kok）を ocf-engine に移植したサンプル。
盤に映り込む駒が、記録された棋譜（62手）を自動で再生する。対局はできない。

```sh
cmake --build build --target chess
./build/samples/chess/ocf_chess
```

| 操作 | 動作 |
| --- | --- |
| 右クリック / Esc | マウスによる視点操作の切り替え / 解除 |
| WASD, E/Q | カメラの移動、上昇/下降 |
| Space | 停止中に1ステップ進める |

テクスチャ、映り込み、駒が踊りだす「CHAOS!」はウィンドウ内のUIで切り替える。

## 構成

- `ChessGame`: 棋譜の再生、他の駒を避ける経路の探索、CHAOS の進行。原作の1フレームを1ステップとし、描画時はステップ間を補間する
- `ChessMeshData`: 原作の輪郭データから駒と盤のメッシュを生成する
- `MarbleTexture`: 大理石テクスチャの生成
- `ChessRenderer`: GPUリソースと描画用コンポーネント。駒の伸縮は `assets/shaders/chess_piece.vert` で行う
- `ChessScene`: シーン、カメラ、UI

映り込みは、上下反転した駒を半透明のマス目の下に描いている。原作はステンシルバッファで盤の範囲に限定するが、
ここでは `chess_piece.frag` で、視線が盤を通らないピクセルを捨てる。

シェーダーの再生成:

```sh
for s in chess_piece.vert chess_piece.frag chess_board.vert chess_board.frag; do
    glslangValidator -V assets/shaders/$s -o assets/shaders/$s.spv
done
```

## 原作との違い

- テクスチャと映り込みは既定でオン（原作はオフ）
- 駒の回転体は8角形ではなく32角形。ライティングは頂点単位ではなくピクセル単位
- 駒の輪郭と枠の法線は形状から計算し直した（原作の式では上下の向きが反映されない）
- 取られる白駒の位置の誤り（`CX2, CY1`）を修正
- 映り込みの有無で CHAOS の速さが変わらない
- ノイズはエンジンの `math::perlin()` を使うため、大理石の模様は異なる
- 速度はフレームレートに依存しない（既定は毎秒30ステップ）

## ライセンス

`ChessGame.cpp`、`ChessMeshData.cpp`、`ChessScene.cpp`、`MarbleTexture.cpp` は原作に由来する。
各ファイル先頭の著作権表示を残すこと。
