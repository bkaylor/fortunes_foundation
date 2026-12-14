
// TODO(bkaylor): Bug list
// Cards on foundations are draggable

// TODO(bkaylor): Feature list
// Undo/redo
// Solver
// Replay seed
// Seed solvability tracking
// Smooth card rotation to/from deposit blocker
// Small animation delay for stacks

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "include/raylib.h"

enum Suit
{
    HEARTS = 0,
    DIAMONDS,
    CLUBS,
    SPADES,
    TAROT
};
typedef enum Suit Suit;
#define MAX_SUITS 5

enum Rank
{
    RANK_A = 0,
    RANK_2, RANK_3, RANK_4, RANK_5, RANK_6, RANK_7, RANK_8, RANK_9, RANK_10,
    RANK_J, RANK_Q, RANK_K,
};
typedef enum Rank Rank;
#define MAX_RANKS 13

#define CARD_COUNT 74

struct Card_Value
{
    Suit suit;
    Rank rank;
};
typedef struct Card_Value Card_Value;

typedef char Card;

enum Stack_Type
{
    STACK = 0,
    DEPOSIT,
    TAROT_DEPOSIT,
    DEPOSIT_BLOCKER,
};
typedef enum Stack_Type Stack_Type;

struct Stack
{
    int id;
    int height;
    int max_height;
    int start_height;
    Card cards[CARD_COUNT];

    Vector2 position;
    Vector2 delta;
};
typedef struct Stack Stack;

#define STACK_COUNT 11
#define DEPOSIT_COUNT 4
#define TAROT_DEPOSIT_COUNT 2

struct Board
{
    Stack stacks[STACK_COUNT];
    Stack deposits[DEPOSIT_COUNT];
    Stack tarot_deposits[TAROT_DEPOSIT_COUNT];
    Card  deposit_blocker;
};
typedef struct Board Board; 

struct Layout
{
    Vector2 target_rect_dimensions;
    Vector2 stack_deltas;
    Vector2 board_dimensions;
    Vector2 board_origin;
    float card_scale;
    Vector2 card_texture_dimensions;
    Vector2 card_dimensions;
};
typedef struct Layout Layout;

struct History
{
    Board boards[256]; 
    int count;
};
typedef struct History History;

struct Game
{
    Board board;
    Layout layout;
    Vector2 card_positions[CARD_COUNT];

    History undo_history;
    History redo_history;

    Card selected_card;

    Vector2 mouse_position;
    bool mouse_is_down;
    Vector2 drag_point;

    unsigned int seed;
};
typedef struct Game Game;

static Card_Value card_values[CARD_COUNT];

void push_history(History *history, Board *board)
{
    int capacity = sizeof(history->boards)/sizeof(Board);

    if (history->count < capacity-1)
    {
        history->boards[history->count] = *board;
        history->count += 1;
    }
}

bool pop_history(History *history, Board *board)
{
    if (history->count > 0)
    {
        *board = history->boards[history->count-1];
        history->count -= 1;
        return true;
    }
    
    return false;
}

void print_card_string_from_id(int id)
{
    Card_Value card_value = card_values[id];

    char suit_letter = '?';
    switch (card_value.suit)
    {
        case HEARTS: suit_letter = 'H'; break;
        case DIAMONDS: suit_letter = 'D'; break;
        case CLUBS: suit_letter = 'C'; break;
        case SPADES: suit_letter = 'S'; break;
        case TAROT: suit_letter = 'T'; break;
    }

    char rank_letter = '?';
    switch(card_value.rank)
    {
        case RANK_A:  rank_letter = 'A'; break;
        case RANK_2:  rank_letter = '2'; break;
        case RANK_3:  rank_letter = '3'; break;
        case RANK_4:  rank_letter = '4'; break;
        case RANK_5:  rank_letter = '5'; break;
        case RANK_6:  rank_letter = '6'; break;
        case RANK_7:  rank_letter = '7'; break;
        case RANK_8:  rank_letter = '8'; break;
        case RANK_9:  rank_letter = '9'; break;
        case RANK_10: rank_letter = 'T'; break;
        case RANK_J:  rank_letter = 'J'; break;
        case RANK_Q:  rank_letter = 'Q'; break;
        case RANK_K:  rank_letter = 'K'; break;
    }

    // TODO(bkaylor): Tarot rank can't be a letter.
    printf("%c%c", suit_letter, rank_letter);
}


float lerp(float a, float b, float t)
{
    return a + t * (b - a);
}

Vector2 lerp_vector2(Vector2 a, Vector2 b, float t)
{
    return (Vector2){
        .x = lerp(a.x, b.x, t),
        .y = lerp(a.y, b.y, t),
    };
}

Vector2 add_vector2(Vector2 a, Vector2 b)
{
    return (Vector2){
        .x = a.x + b.x,
        .y = a.y + b.y,
    };
}

Vector2 scale_vector2(Vector2 a, float scale)
{
    return (Vector2){
        .x = a.x * scale,
        .y = a.y * scale,
    };
}

float length_of_vector2(Vector2 a)
{
    return sqrtf(a.x*a.x + a.y*a.y);
}

Vector2 normalize_vector2(Vector2 a)
{
    float length = length_of_vector2(a);
    return (Vector2){
        .x = a.x / length, 
        .y = a.y / length,
    };
}

Vector2 get_vector_between(Vector2 a, Vector2 b)
{
    return (Vector2){
        .x = b.x - a.x, 
        .y = b.y - a.y,
    };
}


bool equal_vec2(Vector2 a, Vector2 b)
{
    return b.x == a.x && b.y == a.y;
}


// Get the spritesheet rectangle for a given card.
Rectangle get_card_rec(Card card)
{
    Card_Value c = card_values[card]; 

    Rectangle result = {0};
    if (c.suit != TAROT)
    {
        result = (Rectangle){
            .x = 11.0f + (c.rank * 65.0f),
            .y = 2.0f + (c.suit * 65.0f),
            .width = 42.0f,
            .height = 60.0f,
        };
    }
    else
    {
        result = (Rectangle){
            .x = 11.0f + (13 * 65.0f),
            .y = 2.0f,
            .width = 42.0f,
            .height = 60.0f,
        };
    }

    return result;
}

// Randomly shuffle the deck.

// TODO(bkaylor): Ensure each board is actually solvable.
//
// "Only ~1% of random deals are winnable, so the game comes with a database of deals that were predetermined 
// to be winnable. They have a lot of "coincidences" in how the cards are ordered, because  that's what it 
// takes for it to be possible to win a deal."
//   - Zach Barth
// https://x.com/zachtronics/status/1705261182930784629
//
// And, he says that the game includes "20,000" different seeds for known solvable boards.
// https://x.com/zachtronics/status/1705345462423974180
//
// "The AI is just a conventional breadth-first search AI that tries to make all possible moves in parallel 
// while pursuing the most promising paths and avoiding redundant work."
// https://x.com/zachtronics/status/1705261182930784629
void shuffle_deck(Card *deck)
{
    int length = CARD_COUNT-4;
    for (int i = length-1; i > 0; i -= 1)
    {
        int j = GetRandomValue(0, i);
        Card temp = deck[j];
        deck[j] = deck[i];
        deck[i] = temp;
    }
}

void move_card_to_index(Card *deck, int id, int index)
{
    for (int i = 0; i < CARD_COUNT; i += 1)
    {
        if (deck[i] == id)
        {
            Card temp = deck[index];
            deck[index] = deck[i];
            deck[i] = temp;
        }
    }
}

void move_aces_to_back(Card *deck)
{
    for (int i = 0; i < 4; i += 1) 
    {
        move_card_to_index(deck, 13*i, CARD_COUNT-(4-i));
    }
}

int peek_stack(Stack stack)
{
    int result = -1;
    if (stack.height > 0)
    {
        result = stack.cards[stack.height-1];
    }
    return result;
}

Stack_Type get_stack_type_from_id(int id)
{
    Stack_Type result = STACK;

    if (id < STACK_COUNT)
    {
        result = STACK;
    }
    else if (id < STACK_COUNT + DEPOSIT_COUNT)
    {
        result = DEPOSIT;
    }
    else if (id < STACK_COUNT + DEPOSIT_COUNT + TAROT_DEPOSIT_COUNT)
    {
        result = TAROT_DEPOSIT;
    }
    else
    {
        result = DEPOSIT_BLOCKER;
    }

    return result;
}

Stack *get_stack_from_id(Board *board, int id)
{
    Stack *result = NULL;

    if (id != -1)
    {
        if (id < STACK_COUNT)
        {
            result = &board->stacks[id];
        }
        else if (id < STACK_COUNT + DEPOSIT_COUNT)
        {
            result = &board->deposits[id - STACK_COUNT];
        }
        else
        {
            result = &board->tarot_deposits[id - (STACK_COUNT + DEPOSIT_COUNT)];
        }
    }

    return result;
}

int get_card_id_from_suit_and_rank(Suit suit, Rank rank)
{
    return suit * MAX_RANKS + rank;
}

Stack *get_stack_with_card(Board *board, Card card)
{
    Stack *result = NULL;

    int total_stack_count = STACK_COUNT + DEPOSIT_COUNT + TAROT_DEPOSIT_COUNT;
    for (int i = 0; i < total_stack_count; i += 1)
    {
        Stack *stack = get_stack_from_id(board, i);
        if (stack->height > 0 && stack->cards[stack->height-1] == card)
        {
            result = stack;
            break;
        }
    }

    return result;
}

bool move_card_to_stack(Board *board, Stack *stack, Card card)
{
    bool result = false;

    if (stack->height < stack->max_height)
    {
        Stack *old_stack = get_stack_with_card(board, card);
        if (card == board->deposit_blocker)
        {
            board->deposit_blocker = -1;
        }
        else
        {
            old_stack->height -= 1;
        }

        stack->cards[stack->height] = card;
        stack->height += 1;

        result = true;
    }

    return result;
}

void draw_card(Card c, Vector2 card_position, Vector2 card_dimensions, Texture texture, float rotation, 
        Font font, float font_size, float font_spacing)
{
    Rectangle source = get_card_rec(c);
    Rectangle dest = {
        .x = card_position.x,
        .y = card_position.y,
        .width = card_dimensions.x,
        .height = card_dimensions.y,
    };

    Card_Value card = card_values[c];

    Color color = RAYWHITE;
    if (card.suit == HEARTS)
    {
        color = DARKGREEN;
    }
    else if (card.suit == DIAMONDS)
    {
        color = GOLD;
    }
    else if (card.suit == CLUBS)
    {
        color = MAROON;
    }
    else if (card.suit == SPADES)
    {
        color = BLUE;
    }
    DrawTexturePro(texture, source, dest, (Vector2){0, 0}, rotation, color);

    // For tarot cards, also draw the number 0-21.
    if (card.suit == TAROT)
    {
        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%d", card.rank);

        Vector2 card_text_position = (Vector2){card_position.x + 28, card_position.y + 8};
        if (rotation == 90)
        {
            card_text_position.x -= 100;
            card_text_position.y += 15;
        }

        DrawTextEx(font, buffer, card_text_position, font_size, font_spacing, BLACK); 
    }
}

bool can_stack(Stack stack, Card c)
{
    bool can = false;
    if (stack.height != 0)
    {
        Card_Value last_card = card_values[stack.cards[stack.height-1]];
        Card_Value card = card_values[c];
        can = (last_card.suit == card.suit && 
                (abs(last_card.rank - card.rank) == 1));
    }
    else // Dropping onto empty stack
    {
        can = true;
    }

    return can;
}

Rectangle get_target_rect_for_stack(Game *game, Stack stack, Layout layout)
{
    Rectangle result;
    if (stack.height != 0)
    {
        Card last_card = stack.cards[stack.height-1];
        result = (Rectangle){
            .x = game->card_positions[last_card].x - (layout.target_rect_dimensions.x/2),
            .y = game->card_positions[last_card].y,
            .width = layout.target_rect_dimensions.x,
            .height = layout.target_rect_dimensions.y,
        };
    }
    else // Dropping onto empty stack
    {
        // TODO(bkaylor): Why is `i` here? Maybe we shouldn't have to on-the-fly recompute the position
        // of each stack ... or each stack could just know which one it is.
        result = (Rectangle){
            .x = layout.board_origin.x + (stack.id * layout.stack_deltas.x) - 
                (layout.target_rect_dimensions.x/2),
            .y = layout.board_origin.y,
            .width = layout.target_rect_dimensions.x,
            .height = layout.target_rect_dimensions.y,
        };
    }

    return result;
}

bool card_is_draggable(Board *b, Card c)
{
    Stack *s = get_stack_with_card(b, c);
    return s != NULL;
}

void compute_final_card_positions(Game *game, Vector2 *final_card_positions)
{
    Board board = game->board;

    // Update positions of cards in stacks
    for (int i = 0; i < STACK_COUNT; i += 1)
    {
        Stack *stack = &board.stacks[i]; 
        for (int j = 0; j < stack->height; j += 1)
        {
            Card card = stack->cards[j];
            final_card_positions[card] = add_vector2(stack->position, scale_vector2(stack->delta, (float)j));
        }
    }

    // Update positions of cards in deposits
    for (int i = 0; i < DEPOSIT_COUNT; i += 1)
    {
        Stack *deposit = &board.deposits[i];
        for (int j = 0; j < deposit->height; j += 1)
        {
            Card card = deposit->cards[j];
            final_card_positions[card] = add_vector2(deposit->position, scale_vector2(deposit->delta, (float)j));
        }
    }

    // Update positions of cards in tarot deposits
    {
        Stack *deposit = &board.tarot_deposits[0];
        for (int j = 0; j < deposit->height; j += 1)
        {
            Card card = deposit->cards[j];
            final_card_positions[card] = add_vector2(deposit->position, scale_vector2(deposit->delta, (float)j));
        }
    }

    {
        Stack *deposit = &board.tarot_deposits[1];
        for (int j = 0; j < deposit->height; j += 1)
        {
            Card card = deposit->cards[j];
            final_card_positions[card] = add_vector2(deposit->position, scale_vector2(deposit->delta, (float)j));
        }
    }

    // Update position of deposit blocker card
    if (board.deposit_blocker != -1 && (board.deposit_blocker != game->selected_card))
    {
        final_card_positions[board.deposit_blocker] = (Vector2){
            .x = game->layout.board_origin.x + (((STACK_COUNT-1.5f)*game->layout.stack_deltas.x)),
            .y = game->layout.board_origin.y - (game->layout.card_dimensions.y + game->layout.stack_deltas.y) + game->layout.card_dimensions.x/3,
        };
    }
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    Vector2 window_size = {1920, 1080};
    InitWindow((int)window_size.x, (int)window_size.y, "Fortune's Foundation");
    Font font = LoadFontEx("Constantia.ttf", 32, NULL, 0);
    SetTargetFPS(144);

    float dt = 0.0f;
    
    int win_count = 0;

    char *texture_filename = "cards/cardsLarge_tilemap.png";
    Texture2D texture = LoadTexture(texture_filename);

    bool is_stack_move = true;

    //
    // Setup deck.
    //

    // Build static card_values table
    int index = 0;
    for (int i = 0; i < 52; i += 1)
    {
        card_values[index] = (Card_Value){
            .suit = i / MAX_RANKS,
            .rank = i % MAX_RANKS,
        };

        index += 1;
    }

    for (int i = 0; i < 22; i += 1)
    {
        card_values[index] = (Card_Value){
            .suit = TAROT,
            .rank = i,
        };

        index += 1;
    }

    Card deck[CARD_COUNT];
    for (int i = 0; i < CARD_COUNT; i += 1) deck[i] = (char)i;

    for (int i = 0; i < CARD_COUNT; i += 1)
    {
        printf("ID %d:\t", i); print_card_string_from_id(i); printf("\n");
    }

    // Setup game.
    static Game game;
    game.seed = 0;
    Board *board = &game.board;
    board->deposit_blocker = -1;

    int deposit_max_height = 15;
    int stack_padding = 15;

    game.drag_point = (Vector2){0.0f, 0.0f};

    Layout *layout = &game.layout;
    layout->card_scale = 2.0f;
    layout->card_texture_dimensions = (Vector2){
        .x = 42,
        .y = 60,
    };
    layout->card_dimensions = (Vector2){
        .x = layout->card_texture_dimensions.x * layout->card_scale,
        .y = layout->card_texture_dimensions.y * layout->card_scale,
    };
    layout->target_rect_dimensions = (Vector2){
        .x = 120.0f,
        .y = 400.0f,
    };
    layout->stack_deltas = (Vector2){
        .x = layout->card_dimensions.x + stack_padding,
        .y = 20 * layout->card_scale,
    };
    layout->board_dimensions = (Vector2){
        .x = layout->stack_deltas.x * STACK_COUNT,
        .y = layout->stack_deltas.y * deposit_max_height,
    };
    layout->board_origin = (Vector2){
        .x = window_size.x/2 - layout->board_dimensions.x/2,
        .y = window_size.y/2 - layout->board_dimensions.y/3,
    };


    for (int i = 0; i < STACK_COUNT; i += 1)
    {
        board->stacks[i].id = i;
        board->stacks[i].height = 0;
        board->stacks[i].max_height = deposit_max_height;
        board->stacks[i].start_height = 7;
        board->stacks[i].position = (Vector2){
            .x = layout->board_origin.x + (i * layout->stack_deltas.x),
            .y = layout->board_origin.y,
        };
        board->stacks[i].delta = (Vector2){
            .x = 0.0f,
            .y = layout->stack_deltas.y,
        };
    }

    for (int i = 0; i < DEPOSIT_COUNT; i += 1)
    {
        board->deposits[i] = (Stack){
            .id = STACK_COUNT + i,
            .height = 0,
            .max_height = 13,
            .start_height = 1,
            .position = (Vector2){
                .x = layout->board_origin.x + ((STACK_COUNT-(4-i))*layout->stack_deltas.x),
                .y = layout->board_origin.y - (layout->card_dimensions.y + layout->stack_deltas.y),
            },
            .delta = (Vector2){
                .x = 0.0f,
                .y = 0.0f,
            },
        };
    }

    {
        board->tarot_deposits[0] = (Stack){
            .id = STACK_COUNT + DEPOSIT_COUNT + 0,
            .height = 0,
            .max_height = 22,
            .start_height = 0,
            .position = (Vector2){
                .x = layout->board_origin.x,
                .y = layout->board_origin.y - (layout->card_dimensions.y + layout->stack_deltas.y),
            },
            .delta = (Vector2){
                .x = 10.0f,
                .y = 0.0f,
            },
        };
    }

    {
        board->tarot_deposits[1] = (Stack){
            .id = STACK_COUNT + DEPOSIT_COUNT + 1,
            .height = 0,
            .max_height = 22,
            .start_height = 0,
            .position = (Vector2){
                .x = layout->board_origin.x + (layout->stack_deltas.x * 4),
                .y = layout->board_origin.y - (layout->card_dimensions.y + layout->stack_deltas.y),
            },
            .delta = (Vector2){
                .x = -10.0f,
                .y =  0.0f,
            },
        };
    }

    bool first_time = true;
    bool should_reset = false;
    bool should_undo = false;
    bool should_redo = false;
    while (!WindowShouldClose())
    {
        dt = GetFrameTime() * 1000;

        //
        // Input.
        // 
        game.mouse_position = GetMousePosition();

        // TODO(bkaylor): Check if mouse is _pressed_ this frame, instead of down. 
        // Otherwise, you can pick up a card while dragging the mouse when you 
        // aren't holding a card.
        game.mouse_is_down = IsMouseButtonDown(0) || IsMouseButtonDown(1);

        should_reset = (should_reset || first_time || IsKeyPressed(KEY_R));

        // TODO(bkaylor): Add an undo button. In Fortune's Foundation, it's a button 
        // at the top middle of the screen. We could do either a button, or just 
        // a key (or key chord).
        should_undo = IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_Z);
        should_redo = IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_Y);

        // TODO(bkaylor): Add a "check if stuck" button. This is big- would require 
        // essentially writing a solver.

        if (should_reset)
        {
            SetRandomSeed(game.seed++);

            shuffle_deck(deck);
            move_aces_to_back(deck);

            // Reset stacks
            for (int i = 0; i < STACK_COUNT; i += 1)
            {
                Stack *stack = &board->stacks[i]; 
                stack->height = 0;
            }

            // Reset deposits and deposit aces
            for (int i = 0; i < DEPOSIT_COUNT; i += 1)
            {
                Stack *deposit = &board->deposits[i];
                deposit->height = 0;

                deposit->cards[deposit->height] = deck[CARD_COUNT-(4-i)];
                deposit->height += 1;
            }

            // Reset tarot deposits
            for (int i = 0; i < TAROT_DEPOSIT_COUNT; i += 1)
            {
                Stack *tarot_deposit = &board->tarot_deposits[i];
                tarot_deposit->height = 0;
            }

            // Reset deposit blocker
            board->deposit_blocker = -1;

            // Reset history
            game.undo_history.count = 0;
            game.redo_history.count = 0;

            // Distribute cards to stacks
            int card_index = 0;
            for (int i = 0; i < STACK_COUNT; i += 1)
            {
                // Skip middle stack.
                if (i == 5) continue;

                Stack *stack = &board->stacks[i];
                stack->height = 0;

                while (stack->height < stack->start_height)
                {
                    Card c = deck[card_index];

                    stack->cards[stack->height] = c;
                    stack->height += 1;
                    // c->stack_id = i;

                    card_index += 1;
                }
            }

            should_reset = false;
            first_time = false;

            game.selected_card = -1;
        }

        if (should_undo)
        {
            Board undo_board;
            if (pop_history(&game.undo_history, &undo_board))
            {
                push_history(&game.redo_history, &game.board);
                game.board = undo_board;
            }

            should_undo = false;
        }

        if (should_redo)
        {
            Board redo_board;
            if (pop_history(&game.redo_history, &redo_board))
            {
                push_history(&game.undo_history, &game.board);
                game.board = redo_board;
            }
            should_redo = false;
        }

        //
        // Update.
        //
        // void SetRandomSeed(unsigned int seed);
        // int GetRandomValue(int min, int max);

        // Handle dragging.
        if (game.mouse_is_down)
        {
            if (game.selected_card == -1)
            {
                // Check for collision with draggable cards
                float selected_card_best_y = 0;
                for (int i = 0; i < CARD_COUNT; i += 1)
                {
                    Card c = deck[i];
                    if (card_is_draggable(board, c) && (c != board->deposit_blocker))
                    {
                        Rectangle card_rec = {
                            .x = game.card_positions[c].x,
                            .y = game.card_positions[c].y,
                            .width = layout->card_dimensions.x,
                            .height = layout->card_dimensions.y,
                        };

                        bool mouse_is_over_card = CheckCollisionPointRec(game.mouse_position, card_rec);
                        if (mouse_is_over_card)
                        {
                            if (game.card_positions[c].y > selected_card_best_y)
                            {
                                selected_card_best_y = game.card_positions[c].y;
                                game.selected_card = c;
                            }
                        }
                    }
                }

                // Check for collision with deposit blocker. 
                Card c = board->deposit_blocker;
                if (c != -1)
                {
                    Rectangle card_rec = {
                        .x = game.card_positions[c].x - layout->card_dimensions.y,
                        .y = game.card_positions[c].y,
                        .width = layout->card_dimensions.y,
                        .height = layout->card_dimensions.x,
                    };

                    bool mouse_is_over_card = CheckCollisionPointRec(game.mouse_position, card_rec);
                    if (mouse_is_over_card)
                    {
                        if (game.card_positions[c].y > selected_card_best_y)
                        {
                            selected_card_best_y = game.card_positions[c].y;
                            game.selected_card = c;
                        }
                    }
                }

                if (game.selected_card != -1)
                {
                    is_stack_move = IsMouseButtonDown(0);
                    game.drag_point = (Vector2){
                        .x = game.mouse_position.x - game.card_positions[game.selected_card].x,
                        .y = game.mouse_position.y - game.card_positions[game.selected_card].y,
                    };
                }
            }
        }
        else // Mouse is up
        {
            if (game.selected_card != -1)
            {
                // Handle card release. Check against target rects.
                // One target rect for each stack.
                Vector2 position_to_use_for_collision = game.card_positions[game.selected_card];
                if (game.selected_card == board->deposit_blocker)
                {
                    position_to_use_for_collision.x -= layout->card_dimensions.y/2;
                }

                for (int i = 0; i < STACK_COUNT; i += 1)
                {
                    Stack *stack = &board->stacks[i]; 
                    if (stack->height == stack->max_height) continue;

                    bool can_place = can_stack(*stack, game.selected_card);

                    Rectangle stack_target_rect = get_target_rect_for_stack(&game, *stack, *layout);
                    bool card_is_over_stack = CheckCollisionPointRec(position_to_use_for_collision, 
                            stack_target_rect);
                    if (card_is_over_stack && can_place)
                    {
                        // Count up cards to move in this stack
                        Stack *source_stack = NULL;
                        int cards_in_stack = 1;
                        if (is_stack_move)
                        {
                            source_stack = get_stack_with_card(board, game.selected_card);
                            Card pc_id= game.selected_card;
                            Card_Value previous_card = card_values[pc_id];

                            if (source_stack != NULL)
                            {
                                while ((source_stack->height - cards_in_stack) > 0)
                                {
                                    int next_index = (source_stack->height-1) - cards_in_stack;
                                    Card next_card_id = source_stack->cards[next_index];
                                    Card_Value next_card = card_values[next_card_id];
                                    can_place = (next_card.suit == previous_card.suit && 
                                            (abs(next_card.rank - previous_card.rank) == 1));
                                    if (can_place)
                                    {
                                        cards_in_stack += 1;
                                        previous_card = next_card;
                                    }
                                    else
                                    {
                                        break;
                                    }
                                }
                            }
                        }

                        push_history(&game.undo_history, &game.board);

                        if (cards_in_stack <= 1)
                        {
                            move_card_to_stack(board, stack, game.selected_card);
                        }
                        else
                        {
                            // Actually move the cards
                            for (int j = 0; j < cards_in_stack; j += 1)
                            {
                                move_card_to_stack(board, stack, source_stack->cards[source_stack->height-1]);
                            }
                        }

                        break;
                    }
                }

                // Four target rects for deposits.
                for (int i = 0; i < DEPOSIT_COUNT; i += 1)
                {
                    Stack *deposit = &board->deposits[i]; 
                    Rectangle deposit_target_rect = get_target_rect_for_stack(&game, *deposit, *layout);
                    bool can_place = can_stack(*deposit, game.selected_card);

                    bool card_is_over_deposit = CheckCollisionPointRec(position_to_use_for_collision, 
                            deposit_target_rect);
                    if (card_is_over_deposit && can_place)
                    {
                        push_history(&game.undo_history, &game.board);
                        move_card_to_stack(board, deposit, game.selected_card);
                        break;
                    }
                }

                // Two target rects for tarot deposits.
                {
                    Stack *tarot_deposit = &board->tarot_deposits[0]; 
                    Rectangle tarot_deposit_target_rect = get_target_rect_for_stack(&game, *tarot_deposit, *layout);
                    bool can_place = can_stack(*tarot_deposit, game.selected_card);
                    bool card_is_over_tarot_deposit = CheckCollisionPointRec(position_to_use_for_collision,
                            tarot_deposit_target_rect);
                    if (card_is_over_tarot_deposit && can_place)
                    {
                        push_history(&game.undo_history, &game.board);
                        move_card_to_stack(board, tarot_deposit, game.selected_card);
                    }
                }

                {
                    Stack *tarot_deposit = &board->tarot_deposits[1]; 
                    Rectangle tarot_deposit_target_rect = get_target_rect_for_stack(&game, *tarot_deposit, *layout);
                    bool can_place = can_stack(*tarot_deposit, game.selected_card);
                    bool card_is_over_tarot_deposit = CheckCollisionPointRec(
                            game.card_positions[game.selected_card], tarot_deposit_target_rect);
                    if (card_is_over_tarot_deposit && can_place)
                    {
                        push_history(&game.undo_history, &game.board);
                        move_card_to_stack(board, tarot_deposit, game.selected_card);
                    }
                }

                // One target rect for free space.
                if (board->deposit_blocker == -1)
                {
                    Rectangle deposit_blocker_target_rect = {
                        .x = layout->board_origin.x + ((STACK_COUNT-4)*layout->stack_deltas.x),
                        .y = layout->board_origin.y - (layout->card_dimensions.y + layout->stack_deltas.y),
                        .width = layout->card_dimensions.x * 4,
                        .height = layout->card_dimensions.y,
                    };

                    bool card_is_over_deposit_blocker = CheckCollisionPointRec(
                            game.card_positions[game.selected_card], deposit_blocker_target_rect);
                    if (card_is_over_deposit_blocker)
                    {
                        push_history(&game.undo_history, &game.board);

                        // Move selected card to deposit blocker space.
                        int old_stack_id = get_stack_with_card(board, game.selected_card)->id;
                        board->stacks[old_stack_id].height -= 1;

                        board->deposit_blocker = game.selected_card;
                    }
                }

                game.selected_card = -1;
            }
        }

        // Check for exposed cards to automove.
        int cards_to_move_count = 0;
        int cards_to_move[6];
        int destination_stacks[6];
 
        // Check the next card for each deposit
        if (board->deposit_blocker == -1)
        {
            for (int i = 0; i < DEPOSIT_COUNT; i += 1)
            {
                Stack *deposit = &board->deposits[i];
                if (deposit->height != 0)
                {
                    int card_id = peek_stack(*deposit);
                    Card_Value top_card = card_values[card_id];
                    if (top_card.rank != RANK_K)
                    {
                        cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(top_card.suit, top_card.rank+1);
                        destination_stacks[cards_to_move_count] = deposit->id;
                        cards_to_move_count += 1;
                    }
                }
            }
        }

        // Check next card for each tarot deposit
        if (board->tarot_deposits[0].height + board->tarot_deposits[1].height < 22)
        {
            {
                Stack *deposit = &board->tarot_deposits[0];
                if (deposit->height != 0)
                {
                    int card_id = peek_stack(*deposit);
                    Card_Value top_card = card_values[card_id]; 
                    cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(top_card.suit, top_card.rank+1);
                    destination_stacks[cards_to_move_count] = deposit->id;
                    cards_to_move_count += 1;
                }
                else
                {
                    cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(TAROT, 0);
                    destination_stacks[cards_to_move_count] = deposit->id;
                    cards_to_move_count += 1;
                }
            }

            {
                Stack *deposit = &board->tarot_deposits[1];
                if (deposit->height != 0)
                {
                    int card_id = peek_stack(*deposit);
                    Card_Value top_card = card_values[card_id];
                    cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(top_card.suit, top_card.rank-1);
                    destination_stacks[cards_to_move_count] = deposit->id;
                    cards_to_move_count += 1;
                }
                else
                {
                    cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(TAROT, 21);
                    destination_stacks[cards_to_move_count] = deposit->id;
                    cards_to_move_count += 1;
                }
            }
        }

        // Move any movable cards at the top of each stack.
        {
            for (int i = 0; i < STACK_COUNT; i += 1)
            {
                Stack *stack = &board->stacks[i];
                if (stack->height > 0)
                {
                    Card last_card = stack->cards[stack->height-1];
                    for (int j = 0; j < cards_to_move_count; j += 1)
                    {
                        if (last_card == cards_to_move[j])
                        {
                            Stack *target_stack = get_stack_from_id(board, destination_stacks[j]);
                            move_card_to_stack(board, target_stack, last_card);
                        }
                    }
                }
            }
        }

        //
        // Update positions for all cards.
        //
        
        // Compute all the positions for the board, compare to current positions, and bump.
        Vector2 final_card_positions[CARD_COUNT];
        compute_final_card_positions(&game, final_card_positions);

        // Bump
        bool something_is_moving = false;
        for (int i = 0; i < CARD_COUNT; i += 1)
        {
            float bump_size = 1.2f * dt;
            Vector2 vector_between_final_and_current = get_vector_between(game.card_positions[i], 
                    final_card_positions[i]);
            float distance_between_final_and_current = length_of_vector2(vector_between_final_and_current);
            if (distance_between_final_and_current > 5.0f)
            {
                game.card_positions[i] = add_vector2(game.card_positions[i], 
                    scale_vector2(normalize_vector2(vector_between_final_and_current), bump_size)
                );
                something_is_moving = true;
            }
            else
            {
                game.card_positions[i] = final_card_positions[i];
            }
        }

        if (game.selected_card != -1)
        {
            game.card_positions[game.selected_card] = (Vector2){
                .x = game.mouse_position.x - game.drag_point.x,
                .y = game.mouse_position.y - game.drag_point.y,
            };
        }

        // Check if we won.
        if (!something_is_moving)
        {
            int non_empty_stacks = 0;
            for (int i = 0; i < STACK_COUNT; i += 1)
            {
                Stack stack = board->stacks[i]; 
                if (stack.height != 0)
                {
                    non_empty_stacks += 1;
                }
            }

            if (non_empty_stacks == 0)
            {
                win_count += 1;
                should_reset = true;
            }
        }

        // TODO(bkaylor): We should check the deposit blocker, for tarots automoves.

        //
        // Render.
        //
        BeginDrawing();
        
        ClearBackground(RAYWHITE);

        float font_size = 32.0f;
        float font_spacing = 0.0f;
        // Draw title.
#if 0 
        char *text = "Fortune's Foundation";
        Vector2 text_rect = MeasureTextEx(font, text, font_size, font_spacing);
        Vector2 text_position = {
            .x = (window_size.x/2) - (text_rect.x/2),
            .y = 20,
        };
        DrawTextEx(font, text, text_position, font_size, font_spacing, BLACK); 
#endif

        // Draw cards.
        for (int draw_pass = 0; draw_pass < 2; draw_pass += 1)
        {
            int total_stack_count = STACK_COUNT + DEPOSIT_COUNT + TAROT_DEPOSIT_COUNT;
            for (int i = 0; i < total_stack_count; i += 1)
            {
                Stack *stack = get_stack_from_id(board, i);
                for (int j = 0; j < stack->height; j += 1)
                {
                    Card card = stack->cards[j];
                    bool is_moving = !equal_vec2(game.card_positions[card], 
                            final_card_positions[card]);
                    bool should_draw = false;

                    // Pass 0 is non-moving
                    if (draw_pass == 0)
                    {
                        should_draw = !is_moving;
                    }
                    else
                    {
                        should_draw = is_moving;
                    }

                    // pass 1 is moving
                    if (should_draw) 
                    {
                        draw_card(card, game.card_positions[card], layout->card_dimensions, 
                                texture, 0, font, font_size, font_spacing);
                    }
                }
            }
        }

        if (board->deposit_blocker != -1)
        {
            Card card = board->deposit_blocker;
            draw_card(card, game.card_positions[card], layout->card_dimensions, texture, 
                    90.0f, font, font_size, font_spacing);
        }

        if (game.selected_card != -1 && game.selected_card != board->deposit_blocker)
        {
            Card card = game.selected_card;
            draw_card(card, game.card_positions[card], layout->card_dimensions, texture, 
                    0.0f, font, font_size, font_spacing);
        }

        // Draw wins.
        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%d wins", win_count);
        DrawTextEx(font, buffer, (Vector2){20, 80}, font_size, font_spacing, BLACK); 

        EndDrawing();
    }

    CloseWindow();

    return 0;
}

