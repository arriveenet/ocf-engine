// SPDX-License-Identifier: MIT
// Ported from the GLUT chess demo (animate.c, pathplan.c, chess.c, chess.inp).

/*
 * part of the chess demo in the glut distribution.
 *
 * (C) Henk Kok (kok@wins.uva.nl)
 *
 * This file can be freely copied, changed, redistributed, etc. as long as
 * this copyright notice stays intact.
 */
#include "ChessGame.h"

#include <iterator>
#include <vector>

using namespace ocf;

namespace {

// Castling is recorded as two moves
constexpr std::string_view MOVES[] = {
    "d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "f2f3", "e8g8", "h8f8",
    "c1e3", "c7c6", "f1d3", "a7a6", "g1e2", "b7b5", "e1g1", "h1f1", "b8d7", "a1c1", "e7e5",
    "a2a3", "e5d4", "e2d4", "c8b7", "c4b5", "c6b5", "f1e1", "d7e5", "d3f1", "f8e8", "e3f2",
    "d6d5", "e4d5", "f6d5", "c3d5", "d8d5", "a3a4", "g7h6", "c1a1", "e5c4", "a4b5", "a6b5",
    "a1a8", "e8a8", "d1b3", "b7c6", "f1d3", "c4d6", "b3d5", "c6d5", "d4b5", "d6b5", "d3b5",
    "h6g7", "b2b4", "g7c3", "e1d1", "d5b3", "d1b1", "b3a2",
};

constexpr int STEPS_PER_SQUARE = 8;
constexpr int STEPS_PER_CAPTURE = STEPS_PER_SQUARE * 2;
constexpr float SINK_PER_STEP = 1.0f / STEPS_PER_SQUARE / 1.8f;
constexpr float LIFT = 0.2f; // Height of a moving piece above the board

} // namespace

PiecePose PiecePose::interpolate(const PiecePose& from, const PiecePose& to, float t)
{
    PiecePose pose = from;
    pose.position = from.position + (to.position - from.position) * t;
    // A stunt starts and ends in the pose of a piece at rest, so there is nothing to blend
    if (from.stuntTime >= 0.0f) {
        pose.stuntTime = from.stuntTime + t;
    }
    return pose;
}

ChessGame::ChessGame(uint32_t seed)
    : m_random(seed)
{
    for (auto& file : m_board) {
        file.fill(NO_PIECE);
    }
    for (size_t i = 0; i < PIECE_COUNT; i++) {
        // 0 to 7: the first rank of white, 8 to 15: its pawns, 16 to 31: the same for black
        const int row = static_cast<int>(i / 8);
        const Square square = {static_cast<int>(i % 8) + 1, row < 2 ? row + 1 : 10 - row};
        m_board[square.file][square.rank] = static_cast<int>(i);
        m_poses[i].position = toPosition(square);
        m_poses[i].visible = true;
    }
    startNextMove();
    m_previousPoses = m_poses;
}

PieceType ChessGame::getType(size_t piece)
{
    static constexpr PieceType FIRST_RANK[] = {
        PieceType::Rook, PieceType::Knight, PieceType::Bishop, PieceType::Queen,
        PieceType::King, PieceType::Bishop, PieceType::Knight, PieceType::Rook,
    };
    return (piece / 8) % 2 == 0 ? FIRST_RANK[piece % 8] : PieceType::Pawn;
}

PieceColor ChessGame::getColor(size_t piece)
{
    return piece < PIECE_COUNT / 2 ? PieceColor::White : PieceColor::Black;
}

size_t ChessGame::getMoveCount()
{
    return std::size(MOVES);
}

std::string_view ChessGame::getMove() const
{
    return m_stage == Stage::Finished ? std::string_view() : MOVES[m_nextMove - 1];
}

math::vec3 ChessGame::toPosition(const Square& square)
{
    return math::vec3(static_cast<float>(square.file - 1), 0.0f,
                      static_cast<float>(8 - square.rank));
}

void ChessGame::step()
{
    m_previousPoses = m_poses;
    updateStunts();

    switch (m_stage) {
    case Stage::Walk:
    case Stage::Arrive:
        walk();
        break;
    case Stage::Capture:
        m_frame++;
        if (m_capturedPiece != NO_PIECE && m_frame <= STEPS_PER_CAPTURE) {
            m_poses[m_capturedPiece].position.y = -SINK_PER_STEP * static_cast<float>(m_frame);
            break;
        }
        if (m_capturedPiece != NO_PIECE) {
            m_poses[m_capturedPiece].visible = false;
            m_capturedPiece = NO_PIECE;
        }
        m_frame = 0;
        m_stage = Stage::Arrive;
        break;
    case Stage::Finished:
        break;
    }
}

void ChessGame::startNextMove()
{
    if (m_nextMove == getMoveCount()) {
        m_stage = Stage::Finished;
        m_movingPiece = NO_PIECE;
        return;
    }

    const std::string_view move = MOVES[m_nextMove++];
    m_from = {move[0] - 'a' + 1, move[1] - '0'};
    m_destination = {move[2] - 'a' + 1, move[3] - '0'};
    m_movingPiece = m_board[m_from.file][m_from.rank];
    m_capturedPiece = m_board[m_destination.file][m_destination.rank];
    m_board[m_from.file][m_from.rank] = NO_PIECE;
    m_board[m_destination.file][m_destination.rank] = NO_PIECE;

    findPath();
    m_to = m_nextStep[m_from.file][m_from.rank];
    m_stage = (m_to == m_destination) ? Stage::Capture : Stage::Walk;
    m_frame = 0;
    m_poses[m_movingPiece].position.y = LIFT;
}

void ChessGame::walk()
{
    m_frame++;
    if (m_frame >= STEPS_PER_SQUARE) {
        m_frame = 0;
        m_from = m_to;
        if (m_from == m_destination) {
            m_poses[m_movingPiece].position = toPosition(m_destination);
            m_board[m_destination.file][m_destination.rank] = m_movingPiece;
            startNextMove();
            return;
        }
        m_to = m_nextStep[m_from.file][m_from.rank];
        if (m_to == m_destination) {
            m_stage = Stage::Capture;
        }
    }

    const math::vec3 from = toPosition(m_from);
    const math::vec3 to = toPosition(m_to);
    math::vec3 position =
        from + (to - from) * (static_cast<float>(m_frame) / static_cast<float>(STEPS_PER_SQUARE));
    position.y = LIFT;
    m_poses[m_movingPiece].position = position;
}

void ChessGame::findPath()
{
    // Breadth first from the destination, around all other pieces. Straight steps go first, so
    // they are preferred to diagonal ones.
    static constexpr Square STRAIGHT[] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    static constexpr Square DIAGONAL[] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};

    // Without a way through, a piece goes straight to its destination
    for (auto& file : m_nextStep) {
        file.fill(m_destination);
    }

    Grid<bool> visited = {};
    visited[m_destination.file][m_destination.rank] = true;

    std::vector<Square> current = {m_destination};
    std::vector<Square> next;
    const auto visitNeighbors = [&](const auto& offsets) {
        for (const Square& square : current) {
            for (const Square& offset : offsets) {
                const Square neighbor = {square.file + offset.file, square.rank + offset.rank};
                if (neighbor.file < 0 || neighbor.file >= GRID_SIZE || neighbor.rank < 0 ||
                    neighbor.rank >= GRID_SIZE || visited[neighbor.file][neighbor.rank] ||
                    m_board[neighbor.file][neighbor.rank] != NO_PIECE) {
                    continue;
                }
                visited[neighbor.file][neighbor.rank] = true;
                m_nextStep[neighbor.file][neighbor.rank] = square;
                next.push_back(neighbor);
            }
        }
    };
    while (!current.empty() && !visited[m_from.file][m_from.rank]) {
        next.clear();
        visitNeighbors(STRAIGHT);
        visitNeighbors(DIAGONAL);
        current.swap(next);
    }
}

void ChessGame::updateStunts()
{
    for (PiecePose& pose : m_poses) {
        if (!pose.visible) {
            continue;
        }
        if (pose.stuntTime >= 0.0f) {
            pose.stuntTime += 1.0f;
            if (pose.stuntTime >= STUNT_STEPS) {
                pose.stuntTime = -1.0f;
            }
        }
        else if (m_chaos && m_random() % 300 < 4) {
            pose.stuntTime = 0.0f;
            // As in the demo, the last stunt is twice as likely as the others
            static constexpr Stunt STUNTS[] = {Stunt::Jump, Stunt::FlipForward, Stunt::FlipBackward,
                                               Stunt::Rock, Stunt::RockAndSpin, Stunt::RockAndSpin};
            pose.stunt = STUNTS[m_random() % std::size(STUNTS)];
        }
    }
}
