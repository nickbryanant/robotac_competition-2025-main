#include "algo.h"
#include "utils.h"
#include <stdint.h>
#include <string.h>

#ifdef ALGO_STATS
// High-water mark of the trial buffer, checked by test_exhaustive.c
int algo_longest_trial = 0;
#define NOTE_TRIAL_LENGTH(n) do { if ((n) > algo_longest_trial) algo_longest_trial = (n); } while (0)
#else
#define NOTE_TRIAL_LENGTH(n) ((void)0)
#endif

// Collection orders tried for one lookout (in the order the flames are taken).
#if FLAMES_PER_LOOKOUT == 4
static const FlameColor patterns[PHASES][FLAMES_PER_LOOKOUT] = {
    {Red, Red, Blue, Blue},
    {Red, Blue, Red, Blue},
    {Red, Blue, Blue, Red},
    {Blue, Blue, Red, Red},
    {Blue, Red, Blue, Red},
    {Blue, Red, Red, Blue}
};
#elif FLAMES_PER_LOOKOUT == 3
static const FlameColor patterns[PHASES][FLAMES_PER_LOOKOUT] = {
    {Red, Red, Blue},
    {Red, Blue, Red},
    {Red, Blue, Blue},
    {Blue, Blue, Red},
    {Blue, Red, Blue},
    {Blue, Red, Red}
};
#else
#error "FLAMES_PER_LOOKOUT must be 3 or 4"
#endif

/**
 * Score of one high lookout filled with `pattern`, scored the way the
 * simulator scores it (Stats.ts): the robot stores flames in a stack, so it
 * puts them back last-in-first-out, and slots (0,1) and (2,3) score as pairs:
 * 45 if the two colours differ, otherwise 15 per flame.
 */
int lookoutScore(const FlameColor pattern[FLAMES_PER_LOOKOUT]) {
    FlameColor slot[4] = {Empty, Empty, Empty, Empty};
    for (int i = 0; i < FLAMES_PER_LOOKOUT; ++i)
        slot[i] = pattern[FLAMES_PER_LOOKOUT - 1 - i];

    int score = 0;
    for (int j = 0; j < 4; j += 2) {
        int filled = (slot[j] != Empty) + (slot[j + 1] != Empty);
        if (filled == 2 && slot[j] != slot[j + 1])
            score += 45;
        else
            score += 15 * filled;
    }
    return score;
}



//==============================================================================
// MAIN ALGORITHM ENTRY POINT
//==============================================================================

extern void pathFind(BotInstruction *moves, FlameColor *const map) {
    // The flattened map from JavaScript is column-major: map[x * MAP_SIZE + y].
    FlameColor matrix[MAP_SIZE][MAP_SIZE];
    for (int x = 0; x < MAP_SIZE; x++)
        for (int y = 0; y < MAP_SIZE; y++)
            matrix[x][y] = map[x * MAP_SIZE + y];

#ifdef DEBUG_PRINT
    printMap(matrix);
#endif

    Bot bot;  // Position and orientation are set for each strategy tried

    // Find the best sequence of moves to collect and place flames
    optimizeTorchPlacementStrategy(matrix, &bot, moves);
}

/**
 * Executes one complete cycle: collect FLAMES_PER_LOOKOUT flames in the order
 * given by `pattern`, drive to an unused lookout and place them.
 *
 * @return 1 if successful, 0 if impossible to complete
 */
static int processTorchPlacementPhase(
    const FlameColor pattern[FLAMES_PER_LOOKOUT],
    FlameColor map[MAP_SIZE][MAP_SIZE], Bot *const bot,
    uint8_t *moves, uint8_t *insIndex,
    uint8_t *lookoutMap
) {
    Node targetPos;
    
    // Step 1: Collect the flames in the specified pattern
    for (int i = 0; i < FLAMES_PER_LOOKOUT; ++i) {
        FlameColor target = pattern[i];
        // Navigate to the next flame of the target color
        if (!navigateToTarget(target, 0, map, bot, &targetPos, lookoutMap, moves, insIndex)) {
            return 0; // Failed to find path to target flame
        }
        // Collect the flame
        moves[(*insIndex)++] = take;
        map[targetPos.x][targetPos.y] = Empty; // Remove flame from map
    }

    // Step 2: Navigate to lookout position (bottom row)
    FlameColor lastColor = pattern[FLAMES_PER_LOOKOUT - 1];
    if (!navigateToTarget(lastColor, 1, map, bot, &targetPos, lookoutMap, moves, insIndex)) {
        return 0; // Failed to find path to lookout position
    }
    
    // Mark this lookout column as used
    lookoutMap[targetPos.x] = 1;
    
    // Move to the lookout position
    moves[(*insIndex)++] = movf;
    
    // Orient the bot to face downward (for consistent torch placement)
    orientateBot(bot, Bottom, moves, insIndex);
    (*insIndex)++; // Skip redundant index adjustment from orientateBot

    // Step 3: Place the torches side by side, slot 0 first
    static const BotInstruction putInstr[4] = {puth0, puth1, puth2, puth3};
    for (int j = 0; j < FLAMES_PER_LOOKOUT; ++j) {
        moves[(*insIndex)++] = putInstr[j];
    }
    
    return 1; // Successfully completed the phase
}

/**
 * Navigates to a target flame or lookout position
 * 
 * Finds shortest path using BFS and translates it to bot instructions
 */

uint8_t navigateToTarget(
    FlameColor target, uint8_t lookoutFlag,
    FlameColor map[MAP_SIZE][MAP_SIZE], Bot *const bot,
    Node *targetPos, uint8_t *lookoutMap,
    uint8_t *moves, uint8_t *insIndex
) {
    uint8_t found = 0;
    Node visited[MAP_SIZE][MAP_SIZE]; // Stores previous nodes for path reconstruction
    Stack prevNodes;                  // Stack for path storage
    initStack(&prevNodes);
    
    // Find shortest path to target using BFS
    found = BFS(map, bot, target, visited, targetPos, lookoutFlag, lookoutMap);
    
    if (found) {
        // Reconstruct the path from current position to target
        reconstructPath(visited, &prevNodes, *targetPos);
        
        // Generate movement instructions from the path
        generateInstruction(&prevNodes, bot, moves, insIndex);
    }
    
    return found;
}

//==============================================================================
// OPTIMIZATION AND STRATEGY
//==============================================================================

/**
 * Picks the best strategy: every pair of collection patterns (one per lookout)
 * is tried, and the plan with the highest score wins; among equal scores, the
 * one with the fewest instructions.
 *
 * The score depends only on the patterns, so a strategy that can't beat the
 * best score found so far is skipped without simulating it. Only two
 * instruction buffers are kept (best and current), so this fits in the small
 * stack of the robot's STM32 as well as in WebAssembly.
 */
void optimizeTorchPlacementStrategy(
    FlameColor map[MAP_SIZE][MAP_SIZE], Bot *const bot,
    BotInstruction *moves
) {
    FlameColor mapCopy[MAP_SIZE][MAP_SIZE];
    uint8_t lookoutMap[MAP_SIZE];                      // Tracks used lookout columns
    uint8_t best[MAX_INSTRUCTIONS];                    // Best plan found so far
    uint8_t trial[MAX_INSTRUCTIONS];                   // Plan being tried
    uint8_t bestCount = 0;                             // Instructions in the best plan
    int bestScore = -1;                                // Score of the best plan
    
    // Test all combinations of flame collection patterns
    for (int p1 = 0; p1 < PHASES; ++p1) {
        for (int p2 = 0; p2 < PHASES; ++p2) {
            int score = lookoutScore(patterns[p1]) + lookoutScore(patterns[p2]);
            if (score < bestScore)
                continue;  // Can't win: skip without simulating

            // Reset bot state to starting position
            bot->x = 2;
            bot->y = 0;
            bot->orientation = Bottom;
            
            // Reset map and lookout state
            memcpy(mapCopy, map, sizeof mapCopy);
            resetArray(lookoutMap, MAP_SIZE, 0);
            
            uint8_t idx = 0;  // Instruction counter
            
            // Fill the first lookout with pattern p1, then the second with p2.
            // Stop early if a phase fails or the plan is already no better.
            int ok = processTorchPlacementPhase(patterns[p1], mapCopy, bot, trial, &idx, lookoutMap);
            NOTE_TRIAL_LENGTH(idx);
            if (!ok || (score == bestScore && idx >= bestCount))
                continue;
            ok = processTorchPlacementPhase(patterns[p2], mapCopy, bot, trial, &idx, lookoutMap);
            NOTE_TRIAL_LENGTH(idx);
            if (!ok || (score == bestScore && idx >= bestCount))
                continue;
            
            bestScore = score;
            bestCount = idx;
            memcpy(best, trial, idx);
        }
    }
    
    // Copy the best plan out, ending with stop (just stop if nothing worked)
    for (int i = 0; i < bestCount; ++i)
        moves[i] = (BotInstruction)best[i];
    moves[bestCount] = stop;
}

//==============================================================================
// PATHFINDING ALGORITHMS
//==============================================================================

/**
 * Breadth-First Search to find shortest path to target
 * 
 * Searches for:
 * - A flame of the specified color if lookoutFlag=0
 * - A suitable lookout position on bottom row if lookoutFlag=1
 */

int BFS(
    const FlameColor map[MAP_SIZE][MAP_SIZE], Bot *const bot,
    FlameColor target, Node visited[MAP_SIZE][MAP_SIZE], Node *targetPos,
    uint8_t lookoutFlag, uint8_t *lookoutMap
) {
    Queue q;
    Queue *qp = &q;
    initQueue(qp);
    
    // Initialize visited matrix
    initVisitedMatrix(visited);
    visited[bot->x][bot->y].x = -1;
    visited[bot->x][bot->y].y = -1;  // Mark start position
    
    // Start BFS from current bot position
    pushQueue(qp, bot->x, bot->y);
    
    int endReached = 0;
    while (q.size > 0) {
        Node curr = popQueue(qp);
        
        // Check all four cardinal directions (no diagonals)
        for (int dx = -1; dx <= 1; dx++) {
            for (int dy = -1; dy <= 1; dy++) {
                if (dx != 0 && dy != 0)
                    continue;  // Skip diagonals
                if (dx == 0 && dy == 0)
                    continue;  // Skip center
                
                Node neighbor;
                neighbor.x = curr.x + dx;
                neighbor.y = curr.y + dy;
                
                // Skip if outside map boundaries
                if (neighbor.x < 0 || neighbor.y < 0 || neighbor.x >= MAP_SIZE || neighbor.y >= MAP_SIZE)
                    continue;
                
                // Skip obstacles:
                // - In lookout mode: all flames are obstacles
                // - In collect mode: flames of different color are obstacles
                if ((lookoutFlag && map[neighbor.x][neighbor.y] != 0) ||
                    (map[neighbor.x][neighbor.y] != 0 && map[neighbor.x][neighbor.y] != target))
                    continue;
                
                // Skip already visited positions
                if (visited[neighbor.x][neighbor.y].x > -2)
                    continue;
                
                // Record how we reached this position
                visited[neighbor.x][neighbor.y].x = curr.x;
                visited[neighbor.x][neighbor.y].y = curr.y;
                
                // Check if this is a target position:
                // - In lookout mode: position on bottom row that hasn't been used
                // - In collect mode: flame of target color
                if ((lookoutFlag && neighbor.y == 4 && lookoutMap[neighbor.x] == 0) ||
                    map[neighbor.x][neighbor.y] == target) {
                    endReached = 1;
                    targetPos->x = neighbor.x;
                    targetPos->y = neighbor.y;
                    break;
                }
                
                // Continue BFS from this position
                pushQueue(qp, neighbor.x, neighbor.y);
            }
            if (endReached)
                break;
        }
        if (endReached)
            break;
    }
    
    return endReached;  // Return whether a path was found
}

/**
 * Reconstructs path from BFS results
 * 
 * Traces backwards from target position to start position
 */
void reconstructPath(
    const Node visited[MAP_SIZE][MAP_SIZE], Stack *prevNodes,
    const Node targetPos
) {
    Node temp;
    temp.x = targetPos.x;
    temp.y = targetPos.y;
    
    // Build path by following parent pointers backwards
    while (temp.x != -1 && temp.y != -1) {
        pushStack(prevNodes, temp.x, temp.y);
        temp = visited[temp.x][temp.y];
    }
    
    popStack(prevNodes);  // Remove the target position (we don't need to move there)
}

//==============================================================================
// INSTRUCTION GENERATION
//==============================================================================

/**
 * Converts path nodes to bot movement instructions
 * 
 * Generates appropriate movement commands based on the bot's orientation
 * and the direction it needs to move
 */
void generateInstruction(
    Stack *prevNodes, Bot *bot, uint8_t *moves,
    uint8_t *insIndex
) {
    while (prevNodes->size > 0) {
        // Get next position in path
        Node next = popStack(prevNodes);
        
        // Calculate direction vector
        Node dir;
        dir.x = next.x - bot->x;
        dir.y = next.y - bot->y;
        
        // For the final position, orient the bot to face the target
        if (prevNodes->size == 0) {
            // Orient bot based on the direction vector
            if (dir.x == 1 && dir.y == 0) {
                orientateBot(bot, Right, moves, insIndex);
            }
            else if (dir.x == 0 && dir.y == 1) {
                orientateBot(bot, Bottom, moves, insIndex);
            }
            else if (dir.x == -1 && dir.y == 0) {
                orientateBot(bot, Left, moves, insIndex);
            }
            else if (dir.x == 0 && dir.y == -1) {
                orientateBot(bot, Top, moves, insIndex);
            }
        } 
        else { // Generate movement instruction
            // Normalize direction based on bot's current orientation
            Node normalDir = dir;
            normalizeDirection(bot->orientation, &normalDir);
            
            // Select appropriate movement instruction
            if (normalDir.x == -1 && normalDir.y == 0) {
                moves[*insIndex] = movr;  // Move right
            }
            else if (normalDir.x == 0 && normalDir.y == 1) {
                moves[*insIndex] = movf;  // Move forward
            }
            else if (normalDir.x == 1 && normalDir.y == 0) {
                moves[*insIndex] = movl;  // Move left
            }
            else if (normalDir.x == 0 && normalDir.y == -1) {
                moves[*insIndex] = movb;  // Move backward
            }
            // Note: diagonal movements not implemented
        }
        
        // Update bot's position
        bot->x += dir.x;
        bot->y += dir.y;
        
        // Move to next instruction slot
        (*insIndex)++;
    }
}

//==============================================================================
// BOT MOVEMENT UTILITIES
//==============================================================================

/**
 * Transforms a direction vector based on bot's orientation
 * 
 * Converts a global direction (e.g., "south") to a bot-relative
 * direction (e.g., "forward" if bot is facing south)
 */
void normalizeDirection(const BotOrientation orientation, Node *dir) {
    int8_t temp = dir->x;
    switch (orientation) {
        case Bottom:  // Bot facing down (no transformation needed)
            break;
        case Right:   // Bot facing right (rotate vectors 90° clockwise)
            dir->x = -dir->y;
            dir->y = temp;
            break;
        case Top:     // Bot facing up (rotate vectors 180°)
            dir->x = -dir->x;
            dir->y = -dir->y;
            break;
        case Left:    // Bot facing left (rotate vectors 90° counterclockwise)
            dir->x = dir->y;
            dir->y = -temp;
            break;
    }
}

/**
 * Changes bot orientation with appropriate rotation instruction
 * 
 * Determines most efficient rotation to reach target orientation
 */
void orientateBot(
    Bot *bot, BotOrientation orientation, uint8_t *moves,
    uint8_t *insIndex
) {
    // Skip if already correctly oriented
    if (bot->orientation == orientation) {
        (*insIndex)--;  // Adjust index to avoid empty slot
        return;
    }
    
    // Determine rotation based on current and target orientations
    if (bot->orientation == Right) {
        if (orientation == Left)
            moves[*insIndex] = rotb;      // 180° turn
        else if (orientation == Top)
            moves[*insIndex] = rotl;      // 90° left
        else if (orientation == Bottom)
            moves[*insIndex] = rotr;      // 90° right
    } 
    else if (bot->orientation == Bottom) {
        if (orientation == Top)
            moves[*insIndex] = rotb;
        else if (orientation == Right)
            moves[*insIndex] = rotl;
        else if (orientation == Left)
            moves[*insIndex] = rotr;
    } 
    else if (bot->orientation == Left) {
        if (orientation == Right)
            moves[*insIndex] = rotb;
        else if (orientation == Bottom)
            moves[*insIndex] = rotl;
        else if (orientation == Top)
            moves[*insIndex] = rotr;
    } 
    else if (bot->orientation == Top) {
        if (orientation == Bottom)
            moves[*insIndex] = rotb;
        else if (orientation == Left)
            moves[*insIndex] = rotl;
        else if (orientation == Right)
            moves[*insIndex] = rotr;
    }
    
    // Update bot's orientation
    bot->orientation = orientation;
}