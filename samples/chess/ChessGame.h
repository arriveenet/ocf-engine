// SPDX-License-Identifier: MIT
#pragma once

#include <ocf/math/vec3.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string_view>

enum class PieceType : uint8_t { Pawn, Rook, Knight, Bishop, King, Queen };
enum class PieceColor : uint8_t { White, Black };

/** @brief The dances of the chaos mode. */
enum class Stunt : uint8_t {
    Jump,
    FlipForward,
    FlipBackward,
    Rock,
    RockAndSpin,
};

struct PiecePose {
    /** The board covers [-0.5, 7.5] on X and Z at y = 0, and the first rank of white is at z = 7.
     */
    ocf::math::vec3 position = ocf::math::vec3(0.0f);
    Stunt stunt = Stunt::Jump;
    float stuntTime = -1.0f; ///< Steps since the start of the stunt, negative without one
    bool visible = false;

    /** The pose between two consecutive steps. t is in [0, 1]. */
    static PiecePose interpolate(const PiecePose& from, const PiecePose& to, float t);
};

/** @brief Plays a recorded game. One step is one frame of the GLUT chess demo. */
class ChessGame {
public:
    static constexpr size_t PIECE_COUNT = 32;
    static constexpr float STUNT_STEPS = 48.0f;

    explicit ChessGame(uint32_t seed);

    void step();

    /** Pieces randomly perform stunts while enabled. Running ones are always finished. */
    void setChaos(bool chaos) { m_chaos = chaos; }

    static PieceType getType(size_t piece);
    static PieceColor getColor(size_t piece);

    const PiecePose& getPose(size_t piece) const { return m_poses[piece]; }
    const PiecePose& getPreviousPose(size_t piece) const { return m_previousPoses[piece]; }

    static size_t getMoveCount();
    /** The number of the current move from 1, or 0 when the game is over. */
    size_t getMoveNumber() const { return m_stage == Stage::Finished ? 0 : m_nextMove; }
    /** The current move, e.g. "e2e4". Empty when the game is over. */
    std::string_view getMove() const;

private:
    // Files and ranks from 1 to 8. The squares around the board (0 and 9) are used for detours.
    static constexpr int GRID_SIZE = 10;
    static constexpr int NO_PIECE = -1;

    struct Square {
        int file = 0;
        int rank = 0;

        bool operator==(const Square&) const = default;
    };

    template <typename T>
    using Grid = std::array<std::array<T, GRID_SIZE>, GRID_SIZE>;

    enum class Stage {
        Walk,    ///< To the square before the destination
        Capture, ///< Wait there until the captured piece has sunk into the board
        Arrive,  ///< Enter the destination
        Finished,
    };

    void startNextMove();
    void findPath();
    void walk();
    void updateStunts();
    static ocf::math::vec3 toPosition(const Square& square);

    std::array<PiecePose, PIECE_COUNT> m_poses;
    std::array<PiecePose, PIECE_COUNT> m_previousPoses;
    Grid<int> m_board;       // Index of the piece on each square, or NO_PIECE
    Grid<Square> m_nextStep; // The next square on the way to the destination

    size_t m_nextMove = 0;
    Stage m_stage = Stage::Finished;
    int m_frame = 0; // Steps within a square, or of the capture
    int m_movingPiece = NO_PIECE;
    int m_capturedPiece = NO_PIECE;
    Square m_from; // The step between two squares, not the whole move
    Square m_to;
    Square m_destination;

    bool m_chaos = false;
    std::mt19937 m_random;
};
