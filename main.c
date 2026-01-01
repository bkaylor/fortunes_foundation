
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

struct Card_Value
{
    Suit suit;
    Rank rank;
};
typedef struct Card_Value Card_Value;

struct Animation
{
    Vector2 start_position;
    Vector2 end_position;

    float animation_time;
    float total_animation_time;

    int destination_stack;
};
typedef struct Animation Animation;

struct Card 
{
    int id;
    Suit suit;
    Rank rank;
    Vector2 position;
    bool is_draggable;
    int stack_id;

    bool is_animating;
    Animation animation;
};
typedef struct Card Card;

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
    Card *cards[20];

    Vector2 position;
    Vector2 delta;
};
typedef struct Stack Stack;

struct Board
{
    int stack_count;
    Stack stacks[11];

    int deposit_count;
    Stack deposits[4];

    bool deposits_are_blocked;
    Card *deposit_blocker;

    int tarot_deposit_count;
    Stack tarot_deposits[2];
};
typedef struct Board Board; 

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

// Get the spritesheet rectangle for a given card.
Rectangle get_card_rec(Card c)
{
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

// Put one card of each combination of Suit and Rank into the deck.
void fill_deck(Card *deck)
{
    // Standard 52 playing cards, without aces.
    int index = 0;
    for (int i = 0; i < MAX_SUITS-1; i += 1)
    {
        for (int j = 0; j < MAX_RANKS; j += 1)
        {
            if (j == RANK_A)
            {
                continue;
            }

            deck[index] = (Card){
                index,
                i,
                j,
                (Vector2){0.0f, 0.0f,},
                false,
                0,
            };

            index += 1;
        }
    }

    // 22 tarot cards
    for (int i = 0; i <= 21; i += 1)
    {
        deck[index] = (Card){
            index,
            TAROT,
            i,
            (Vector2){0.0f, 0.0f,},
            false,
            0,
        };

        index += 1;
    }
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
    int length = 70;
    for (int i = length-1; i > 0; i -= 1)
    {
        int j = GetRandomValue(0, i);
        Card temp = deck[j];
        deck[j] = deck[i];
        deck[i] = temp;
    }
}

// Compare two cards by y-coordinate.
int compare_cards(const void *a, const void *b)
{
    Card c1 = *(Card *)a;
    Card c2 = *(Card *)b;

    int result = 0;
    if (c1.position.y > c2.position.y) result = 1; 
    if (c1.position.y < c2.position.y) result = -1; 
    return result;
}

int peek_stack(Stack stack)
{
    int result = -1;
    if (stack.height > 0)
    {
        result = stack.cards[stack.height-1]->id;
    }
    return result;
}

Card *get_pointer_to_card_with_id(Board *board, Card *deck, int deck_length, int id)
{
    Card *result = NULL;
    if (id != -1)
    {
        for (int i = 0; i < deck_length; i += 1)
        {
            if (deck[i].id == id)
            {
                result = &deck[i];
            }
        }
    }

    // Must be an ace.
    if (result == NULL)
    {
        for (int i = 0; i < board->deposit_count; i += 1)
        {
            Stack *deposit = &board->deposits[i];
            Card *bottom_card = deposit->cards[0];

            if (bottom_card->id == id)
            {
                result = bottom_card;
            }
        }
    }

    return result;
}

Stack_Type get_stack_type_from_id(Board board, int id)
{
    Stack_Type result = STACK;

    if (id < board.stack_count)
    {
        result = STACK;
    }
    else if (id < board.stack_count + board.deposit_count)
    {
        result = DEPOSIT;
    }
    else if (id < board.stack_count + board.deposit_count + board.tarot_deposit_count)
    {
        result = TAROT_DEPOSIT;
    }
    else
    {
        result = DEPOSIT_BLOCKER;
    }

    return result;
}

bool move_card_to_stack(Board *board, Stack *stack, Card *card)
{
    bool result = false;

    if (stack->height < stack->max_height)
    {
        int old_stack_id = card->stack_id;

        if (get_stack_type_from_id(*board, old_stack_id) != DEPOSIT_BLOCKER)
        {
            board->stacks[old_stack_id].height -= 1;
        }
        else
        {
            board->deposit_blocker = NULL;
            board->deposits_are_blocked = false;
        }

        card->stack_id = stack->id; 
        stack->cards[stack->height] = card;
        stack->height += 1;

        result = true;
    }

    return result;
}

Stack *get_stack_from_id(Board *board, int id)
{
    Stack *result = NULL;

    if (id != -1)
    {
        if (id < board->stack_count)
        {
            result = &board->stacks[id];
        }
        else if (id < board->stack_count + board->deposit_count)
        {
            result = &board->deposits[id - board->stack_count];
        }
        else
        {
            result = &board->tarot_deposits[id - (board->stack_count + board->deposit_count)];
        }
    }

    return result;
}

int get_card_id_from_suit_and_rank(Suit suit, Rank rank)
{
    int result = (suit * (MAX_RANKS-1)) + rank - 1;

    if (suit == TAROT) result += 1;
    return result;
}

void draw_card(Card card, Vector2 card_dest_dimensions, Texture texture, float rotation, 
        Font font, float font_size, float font_spacing)
{
    Rectangle source = get_card_rec(card);
    Rectangle dest = {
        .x = card.position.x,
        .y = card.position.y,
        .width = card_dest_dimensions.x,
        .height = card_dest_dimensions.y,
    };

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

        Vector2 card_text_position = (Vector2){card.position.x + 28, card.position.y + 8};
        if (rotation == 90)
        {
            card_text_position.x -= 100;
            card_text_position.y += 15;
        }

        DrawTextEx(font, buffer, card_text_position, font_size, font_spacing, BLACK); 
    }
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    Vector2 window_size = {1920, 1080};
    InitWindow((int)window_size.x, (int)window_size.y, "Fortune's Foundation");
    Font font = LoadFont("Constantia.ttf");
    SetTargetFPS(144);

    float dt = 0.0f;
    
    int win_count = 0;

    char *texture_filename = "cards/cardsLarge_tilemap.png";
    Texture2D texture = LoadTexture(texture_filename);

    float card_scale = 2.0f;
    Vector2 card_source_dimensions = {
        .x = 42,
        .y = 60,
    };
    Vector2 card_dest_dimensions = {
        .x = card_source_dimensions.x * card_scale,
        .y = card_source_dimensions.y * card_scale,
    };

    Vector2 mouse_position;
    bool mouse_is_down = false;

    Card *selected_card = NULL;
    bool card_is_being_dragged = false;
    bool is_stack_move = true;

    Vector2 drag_point = {
        0.0f, 
        0.0f
    };

    // Setup deck.
    int num_cards = 70; // 52 + 22 - 4
    Card deck[70];
    fill_deck(deck);

    for (int i = 0; i < num_cards; i += 1)
    {
        Card card = deck[i];
        int computed_id = get_card_id_from_suit_and_rank(card.suit, card.rank);
        int actual_id = card.id;

        if (actual_id != computed_id)
        {
            printf("ID computed incorrectly for suit %d and rank %d (Got %d, expected %d)\n", 
                    card.suit, card.rank, computed_id, actual_id);
        }
    }

    Card aces[4];
    for (int i = 0; i < 4; i += 1)
    {
        aces[i] = (Card){
            .id = 70 + i,
            .suit = i,
            .rank = RANK_A,
            .position = (Vector2){0.0f, 0.0f},
            .is_draggable = false,
            .stack_id = -1,
        };
    }

    // Setup board.
    Board board;
    board.deposit_blocker = NULL;
    board.deposits_are_blocked = false;
    board.stack_count = 11;
    board.deposit_count = 4;
    board.tarot_deposit_count = 2;

    int deposit_max_height = 15;
    int stack_padding = 15;

    Vector2 stack_deltas = {
        .x = card_dest_dimensions.x + stack_padding,
        .y = 20 * card_scale,
    };
    Vector2 board_dimensions = {
        .x = stack_deltas.x*board.stack_count,
        .y = stack_deltas.y*deposit_max_height,
    };
    Vector2 board_origin = {
        .x = window_size.x/2 - board_dimensions.x/2,
        .y = window_size.y/2 - board_dimensions.y/3,
    };

    for (int i = 0; i < board.stack_count; i += 1)
    {
        board.stacks[i].id = i;
        board.stacks[i].height = 0;
        board.stacks[i].max_height = deposit_max_height;
        board.stacks[i].start_height = 7;
        board.stacks[i].position = (Vector2){
            .x = board_origin.x + (i * stack_deltas.x),
            .y = board_origin.y,
        };
        board.stacks[i].delta = (Vector2){
            .x = 0.0f,
            .y = stack_deltas.y,
        };
    }

    for (int i = 0; i < board.deposit_count; i += 1)
    {
        board.deposits[i] = (Stack){
            .id = board.stack_count + i,
            .height = 0,
            .max_height = 13,
            .start_height = 1,
            .position = (Vector2){
                .x = board_origin.x + ((board.stack_count-(4-i))*stack_deltas.x),
                .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
            },
            .delta = (Vector2){
                .x = 0.0f,
                .y = 0.0f,
            },
        };
    }

    {
        board.tarot_deposits[0] = (Stack){
            .id = board.stack_count + board.deposit_count + 0,
            .height = 0,
            .max_height = 22,
            .start_height = 0,
            .position = (Vector2){
                .x = board_origin.x,
                .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
            },
            .delta = (Vector2){
                .x = 10.0f,
                .y = 0.0f,
            },
        };
    }
    {
        board.tarot_deposits[1] = (Stack){
            .id = board.stack_count + board.deposit_count + 1,
            .height = 0,
            .max_height = 22,
            .start_height = 0,
            .position = (Vector2){
                .x = board_origin.x + (stack_deltas.x * 4),
                .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
            },
            .delta = (Vector2){
                .x = -10.0f,
                .y =  0.0f,
            },
        };
    }

    bool first_time = true;
    bool should_reset = false;
    while (!WindowShouldClose())
    {
        dt = GetFrameTime() * 1000;

        //
        // Input.
        // 
        // bool IsMouseButtonPressed(int button);  // Check if a mouse button has been pressed once
        // bool IsMouseButtonDown(int button);     // Check if a mouse button is being pressed
        // bool IsMouseButtonReleased(int button); // Check if a mouse button has been released once
        // bool IsMouseButtonUp(int button);       // Check if a mouse button is NOT being pressed
        // Vector2 GetMousePosition(void);         // Get mouse position XY
        // Vector2 GetMouseDelta(void);            // Get mouse delta between frames
        mouse_position = GetMousePosition();

        // TODO(bkaylor): Check if mouse is _pressed_ this frame, instead of down.
        //                Otherwise, you can pick up a card while dragging the mouse when you aren't holding a card.
        mouse_is_down = IsMouseButtonDown(0) || IsMouseButtonDown(1);

        should_reset = (should_reset || first_time || IsKeyPressed(KEY_R));

        // TODO(bkaylor): Add an undo button. In Fortune's Foundation, it's a button at the top middle of the screen.
        //                We could do either a button, or just a key (or key chord).

        // TODO(bkaylor): Add a "check if stuck" button. This is big- would require essentially writing a solver.

        if (should_reset)
        {
            shuffle_deck(deck);

            // Reset stacks
            for (int i = 0; i < board.stack_count; i += 1)
            {
                Stack *stack = &board.stacks[i]; 
                stack->height = 0;
            }

            // Reset deposits and deposit aces
            for (int i = 0; i < board.deposit_count; i += 1)
            {
                Stack *deposit = &board.deposits[i];
                deposit->height = 0;

                deposit->cards[deposit->height] = &aces[i];
                deposit->height += 1;
            }

            // Reset tarot deposits
            for (int i = 0; i < board.tarot_deposit_count; i += 1)
            {
                Stack *tarot_deposit = &board.tarot_deposits[i];
                tarot_deposit->height = 0;
            }

            // Reset deposit blocker
            board.deposit_blocker = NULL;
            board.deposits_are_blocked = false;

            // Stop any animating cards.
            // TODO(bkaylor): There's a weird thing where, if the card is automoving, we reset, AND the "new" board
            // starts automoving the same card on frame 1, it will start automoving from it's mid-animation position 
            // from last board.
            for (int i = 0; i < num_cards; i += 1)
            {
                Card *card = &deck[i];
                card->is_animating = false;
            }

            // Distribute cards to stacks
            int card_index = 0;
            for (int i = 0; i < board.stack_count; i += 1)
            {
                // Skip middle stack.
                if (i == 5) continue;

                Stack *stack = &board.stacks[i];
                stack->height = 0;

                while (stack->height < stack->start_height)
                {
                    Card *c = &deck[card_index];

                    stack->cards[stack->height] = c;
                    stack->height += 1;
                    c->stack_id = i;

                    card_index += 1;
                }
            }

            should_reset = false;
            first_time = false;
        }

        //
        // Update.
        //
        // void SetRandomSeed(unsigned int seed);
        // int GetRandomValue(int min, int max);

        // Handle dragging.
        if (mouse_is_down)
        {
            if (card_is_being_dragged)
            {
                if (selected_card)
                {
                    selected_card->position = (Vector2){
                        .x = mouse_position.x - drag_point.x,
                        .y = mouse_position.y - drag_point.y,
                    };
                }
            }
            else
            {
                // Check for collision with draggable cards
                float selected_card_best_y = 0;
                for (int i = 0; i < num_cards; i += 1)
                {
                    Card *c = &deck[i];
                    if (c->is_draggable && (c != board.deposit_blocker))
                    {
                        Rectangle card_rec = {
                            .x = c->position.x,
                            .y = c->position.y,
                            .width = card_dest_dimensions.x,
                            .height = card_dest_dimensions.y,
                        };

                        bool mouse_is_over_card = CheckCollisionPointRec(mouse_position, card_rec);
                        if (mouse_is_over_card)
                        {
                            if (c->position.y > selected_card_best_y)
                            {
                                selected_card_best_y = c->position.y;
                                selected_card = c;
                            }
                        }
                    }
                }

                // Check for collision with deposit blocker. 
                if (board.deposits_are_blocked)
                {
                    Card *c = board.deposit_blocker;

                    Rectangle card_rec = {
                        .x = c->position.x - card_dest_dimensions.y,
                        .y = c->position.y,
                        .width = card_dest_dimensions.y,
                        .height = card_dest_dimensions.x,
                    };

                    bool mouse_is_over_card = CheckCollisionPointRec(mouse_position, card_rec);
                    if (mouse_is_over_card)
                    {
                        if (c->position.y > selected_card_best_y)
                        {
                            selected_card_best_y = c->position.y;
                            selected_card = c;
                        }
                    }
                }

                if (selected_card)
                {
                    card_is_being_dragged = mouse_is_down;
                    is_stack_move = IsMouseButtonDown(0);
                    drag_point = (Vector2){
                        .x = mouse_position.x - selected_card->position.x,
                        .y = mouse_position.y - selected_card->position.y,
                    };
                }
            }
        }
        else // Mouse is up
        {
            Vector2 target_rect_dimensions = {
                .x = 120.0f,
                .y = 400.0f,
            };

            if (card_is_being_dragged)
            {
                // Handle card release. Check against target rects.
                // One target rect for each stack.
                // TODO(bkaylor): How can we make this better? Add a function to compute drop target rect for a given Stack?
                Vector2 position_to_use_for_collision = selected_card->position;
                if (selected_card == board.deposit_blocker)
                {
                    position_to_use_for_collision.x -= card_dest_dimensions.y/2;
                }

                for (int i = 0; i < board.stack_count; i += 1)
                {
                    Stack *stack = &board.stacks[i]; 
                    if (stack->height == stack->max_height) continue;

                    Rectangle stack_target_rect = {0};

                    bool can_place = false;
                    if (stack->height != 0)
                    {
                        Card *last_card = stack->cards[stack->height-1];
                        stack_target_rect = (Rectangle){
                            .x = last_card->position.x - (target_rect_dimensions.x/2),
                            .y = last_card->position.y,
                            .width = target_rect_dimensions.x,
                            .height = target_rect_dimensions.y,
                        };

                        can_place = (last_card->suit == selected_card->suit && 
                           (abs(last_card->rank - selected_card->rank) == 1));
                    }
                    else // Dropping onto empty stack
                    {
                        stack_target_rect = (Rectangle){
                            .x = board_origin.x + (i * stack_deltas.x) - (target_rect_dimensions.x/2),
                            .y = board_origin.y,
                            .width = target_rect_dimensions.x,
                            .height = target_rect_dimensions.y,
                        };

                        can_place = true;
                    }

                    bool card_is_over_stack = CheckCollisionPointRec(position_to_use_for_collision, stack_target_rect);
                    if (card_is_over_stack && can_place)
                    {
                        // If this is a stack move, move this card, but also setup automove for rest of stack.
                        if (is_stack_move)
                        {
                            Stack *source_stack = &board.stacks[selected_card->stack_id];
                            int cards_stack_moved_so_far = 1;
                            Card *previous_card = selected_card;

                            while ((source_stack->height - cards_stack_moved_so_far) > 0)
                            {
                                int next_index = (source_stack->height-1) - cards_stack_moved_so_far;
                                Card *next_card = source_stack->cards[next_index];
                                bool can_stack = (next_card->suit == previous_card->suit && 
                                   (abs(next_card->rank - previous_card->rank) == 1));
                                if (can_stack)
                                {
                                    Vector2 target_position = add_vector2(
                                        stack->position, 
                                        scale_vector2(stack->delta, (float)(stack->height + cards_stack_moved_so_far + 1))
                                    ); 

                                    next_card->animation = (Animation){
                                        .start_position = next_card->position,
                                        .end_position = target_position,
                                        .animation_time = 0.0f,
                                        .total_animation_time = 200.0f + (50.0f * cards_stack_moved_so_far),
                                        .destination_stack = stack->id,
                                    };

                                    next_card->is_animating = true;

                                    cards_stack_moved_so_far += 1;

                                    previous_card = next_card;
                                }
                                else
                                {
                                    break;
                                }
                            }
                        }

                        move_card_to_stack(&board, stack, selected_card);
                        break;
                    }
                }

                // Four target rects for deposits.
                // TODO(bkaylor): Do we need target rects for deposits? I think cards should always auto-move (?)
                for (int i = 0; i < board.deposit_count; i += 1)
                {
                    Stack *deposit = &board.deposits[i]; 
                    Rectangle deposit_target_rect = {0};

                    Card *last_card = deposit->cards[deposit->height-1];
                    deposit_target_rect = (Rectangle){
                        .x = last_card->position.x - (target_rect_dimensions.x/2),
                        .y = last_card->position.y,
                        .width = target_rect_dimensions.x,
                        .height = target_rect_dimensions.y,
                    };

                    bool can_place = (last_card->suit == selected_card->suit && 
                       (abs(last_card->rank - selected_card->rank) == 1));

                    bool card_is_over_deposit = CheckCollisionPointRec(position_to_use_for_collision, deposit_target_rect);
                    if (card_is_over_deposit && can_place)
                    {
                        move_card_to_stack(&board, deposit, selected_card);
                        break;
                    }
                }

                // Two target rects for tarot deposits.
                // TODO(bkaylor): Do we need these target rects for tarot deposits? They should always auto-move.
                {
                    Stack *tarot_deposit = &board.tarot_deposits[0]; 
                    Rectangle tarot_deposit_target_rect = {0};
                    bool can_place = false;

                    if (tarot_deposit->height != 0)
                    {
                        Card *last_card = tarot_deposit->cards[tarot_deposit->height-1];
                        tarot_deposit_target_rect = (Rectangle){
                            .x = last_card->position.x - (target_rect_dimensions.x/2),
                            .y = last_card->position.y,
                            .width = target_rect_dimensions.x,
                            .height = target_rect_dimensions.y,
                        };

                        can_place = (last_card->suit == selected_card->suit && 
                           (abs(last_card->rank - selected_card->rank) == 1));
                    }
                    else
                    {
                        tarot_deposit_target_rect = (Rectangle){
                            .x = board_origin.x - (target_rect_dimensions.x/2),
                            .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
                            .width = target_rect_dimensions.x,
                            .height = target_rect_dimensions.y,
                        };
                    }

                    bool card_is_over_tarot_deposit = CheckCollisionPointRec(position_to_use_for_collision,
                            tarot_deposit_target_rect);
                    if (card_is_over_tarot_deposit && can_place)
                    {
                        move_card_to_stack(&board, tarot_deposit, selected_card);
                    }
                }

                {
                    Stack *tarot_deposit = &board.tarot_deposits[1]; 
                    Rectangle tarot_deposit_target_rect = {0};
                    bool can_place = false;

                    if (tarot_deposit->height != 0)
                    {
                        Card *last_card = tarot_deposit->cards[tarot_deposit->height-1];
                        tarot_deposit_target_rect = (Rectangle){
                            .x = last_card->position.x - (target_rect_dimensions.x/2),
                            .y = last_card->position.y,
                            .width = target_rect_dimensions.x,
                            .height = target_rect_dimensions.y,
                        };

                        can_place = (last_card->suit == selected_card->suit && 
                           (abs(last_card->rank - selected_card->rank) == 1));
                    }
                    else
                    {
                        tarot_deposit_target_rect = (Rectangle){
                            .x = board_origin.x + (stack_deltas.x * 4) - (target_rect_dimensions.x/2),
                            .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
                            .width = target_rect_dimensions.x,
                            .height = target_rect_dimensions.y,
                        };
                    }

                    bool card_is_over_tarot_deposit = CheckCollisionPointRec(selected_card->position, 
                            tarot_deposit_target_rect);
                    if (card_is_over_tarot_deposit && can_place)
                    {
                        move_card_to_stack(&board, tarot_deposit, selected_card);
                    }
                }

                // One target rect for free space.
                if (!board.deposits_are_blocked)
                {
                    Rectangle deposit_blocker_target_rect = {
                        .x = board_origin.x + ((board.stack_count-4)*stack_deltas.x),
                        .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
                        .width = card_dest_dimensions.x * 4,
                        .height = card_dest_dimensions.y,
                    };

                    bool card_is_over_deposit_blocker = CheckCollisionPointRec(selected_card->position, 
                            deposit_blocker_target_rect);
                    if (card_is_over_deposit_blocker)
                    {
                        // Move selected card to deposit blocker space.
                        int old_stack_id = selected_card->stack_id;
                        board.stacks[old_stack_id].height -= 1;

                        board.deposit_blocker = selected_card;
                        selected_card->stack_id = board.stack_count + board.deposit_count + board.tarot_deposit_count; 
                        board.deposit_blocker = selected_card;
                        board.deposits_are_blocked = true;
                    }
                }

                card_is_being_dragged = false;
                selected_card = NULL;
            }
        }

        // Check for exposed cards to automove.
        int cards_to_move_count = 0;
        int cards_to_move[6];
        int destination_stacks[6];
 
        // Check the next card for each deposit
        if (!board.deposits_are_blocked)
        {
            for (int i = 0; i < board.deposit_count; i += 1)
            {
                Stack *deposit = &board.deposits[i];
                if (deposit->height != 0)
                {
                    int card_id = peek_stack(*deposit);
                    Card *top_card = get_pointer_to_card_with_id(&board, deck, num_cards, card_id);
                    if (top_card->rank != RANK_K)
                    {
                        cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(top_card->suit, top_card->rank+1);
                        destination_stacks[cards_to_move_count] = deposit->id;
                        cards_to_move_count += 1;
                    }
                }
            }
        }

        // Check next card for each tarot deposit
        if (board.tarot_deposits[0].height + board.tarot_deposits[1].height < 22)
        {
            {
                Stack *deposit = &board.tarot_deposits[0];
                if (deposit->height != 0)
                {
                    int card_id = peek_stack(*deposit);
                    Card *top_card = get_pointer_to_card_with_id(&board, deck, num_cards, card_id);
                    cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(top_card->suit, top_card->rank+1);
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
                Stack *deposit = &board.tarot_deposits[1];
                if (deposit->height != 0)
                {
                    int card_id = peek_stack(*deposit);
                    Card *top_card = get_pointer_to_card_with_id(&board, deck, num_cards, card_id);
                    cards_to_move[cards_to_move_count] = get_card_id_from_suit_and_rank(top_card->suit, top_card->rank-1);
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

        // Setup an animation to move any movable cards at the top of each stack.
        // TODO(bkaylor): When tarot cards animate toward a deposit, they don't exactly target the right position. 
        {
            for (int i = 0; i < board.stack_count; i += 1)
            {
                Stack *stack = &board.stacks[i];
                if (stack->height > 0)
                {
                    Card *last_card = stack->cards[stack->height-1];
                    for (int j = 0; j < cards_to_move_count; j += 1)
                    {
                        if (last_card->id == cards_to_move[j] && !last_card->is_animating)
                        {
                            Stack *target_stack = get_stack_from_id(&board, destination_stacks[j]);
                            Vector2 target_position = add_vector2(
                                target_stack->position, 
                                scale_vector2(target_stack->delta, (float)target_stack->height-2)
                            ); 

                            // Setup animation
                            last_card->animation = (Animation){
                                .start_position = last_card->position,
                                .end_position = target_position,
                                .animation_time = 0.0f,
                                .total_animation_time = 300.0f,
                                .destination_stack = destination_stacks[j],
                            };

                            last_card->is_animating = true;
                        }
                    }
                }
            }
        }

        // Update positions for all cards.

        // Handle finished animations
        for (int i = 0; i < num_cards; i += 1)
        {
            Card *card = &deck[i];
            if (card->is_animating)
            {
                if (card->animation.animation_time >= card->animation.total_animation_time)
                {
                    move_card_to_stack(&board, 
                            get_stack_from_id(&board, card->animation.destination_stack), 
                            get_pointer_to_card_with_id(&board, deck, num_cards, card->id));

                    card->is_animating = false;
                }
            }
        }

        // Update positions of cards in stacks
        for (int i = 0; i < board.stack_count; i += 1)
        {
            Stack *stack = &board.stacks[i]; 
            for (int j = 0; j < stack->height; j += 1)
            {
                Card *card = stack->cards[j];

                // Handle animations
                if (card->is_animating)
                {
                    if (card->animation.animation_time < card->animation.total_animation_time)
                    {
                        card->position = lerp_vector2(
                                card->animation.start_position, 
                                card->animation.end_position, 
                                card->animation.animation_time/card->animation.total_animation_time
                        );
                        card->is_draggable = false;

                        card->animation.animation_time += dt;
                    }
                }
                else if (!selected_card || card->id != selected_card->id)
                {
                    card->position = add_vector2(stack->position, scale_vector2(stack->delta, (float)j));

                    card->is_draggable = (j == stack->height-1);
                }
            }
        }

        // Update positions of cards in deposits
        for (int i = 0; i < board.deposit_count; i += 1)
        {
            Stack *deposit = &board.deposits[i];
            for (int j = 0; j < deposit->height; j += 1)
            {
                Card *card = deposit->cards[j];
                card->position = add_vector2(deposit->position, scale_vector2(deposit->delta, (float)j));
            }
        }

        // Update positions of cards in tarot deposits
        {
            Stack *deposit = &board.tarot_deposits[0];
            for (int j = 0; j < deposit->height; j += 1)
            {
                Card *card = deposit->cards[j];
                card->position = (Vector2){
                    .x = board_origin.x + (j * 2),
                    .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
                };
                card->position = add_vector2(deposit->position, scale_vector2(deposit->delta, (float)j));
            }
        }

        {
            Stack *deposit = &board.tarot_deposits[1];
            for (int j = 0; j < deposit->height; j += 1)
            {
                Card *card = deposit->cards[j];
                card->position = add_vector2(deposit->position, scale_vector2(deposit->delta, (float)j));
            }
        }

        // Update position of deposit blocker card
        if (board.deposits_are_blocked && (board.deposit_blocker != selected_card))
        {
            board.deposit_blocker->position = (Vector2){
                .x = board_origin.x + (((board.stack_count-1.5f)*stack_deltas.x)),
                .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y) + card_dest_dimensions.x/3,
            };
        }


        // Check if we won.
        int non_empty_stacks = 0;
        for (int i = 0; i < board.stack_count; i += 1)
        {
            Stack stack = board.stacks[i]; 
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
        

        // TODO(bkaylor): We should check the deposit blocker, for tarots automoves.

        // Sort the cards by Y coordinate, so they draw in the right order.
        // Card render_deck[52];
        // memcpy(render_deck, deck, sizeof(deck));
        // qsort(render_deck, num_cards, sizeof(Card), compare_cards);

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
        
        // Draw deposits.
        for (int i = 0; i < board.deposit_count; i += 1)
        {
            Stack *deposit = &board.deposits[i];

            Card card = *(deposit->cards[deposit->height-1]);
            draw_card(card, card_dest_dimensions, texture, 0, font, font_size, font_spacing);
        }

        // Draw tarot deposits.
        {
            Stack *deposit = &board.tarot_deposits[0];
            if (deposit->height > 0)
            {
                for (int j = 0; j < deposit->height; j += 1)
                {
                    Card card = *(deposit->cards[j]);
                    draw_card(card, card_dest_dimensions, texture, 0, font, font_size, font_spacing);
                }
            }
        }
        {
            Stack *deposit = &board.tarot_deposits[1];
            if (deposit->height > 0)
            {
                for (int j = 0; j < deposit->height; j += 1)
                {
                    Card card = *(deposit->cards[j]);
                    draw_card(card, card_dest_dimensions, texture, 0, font, font_size, font_spacing);
                }
            }
        }

        // Draw stacks.
        for (int i = 0; i < board.stack_count; i += 1)
        {
            Stack *stack = &board.stacks[i]; 
            for (int j = 0; j < stack->height; j += 1)
            {
                Card card = *(stack->cards[j]);
                draw_card(card, card_dest_dimensions, texture, 0, font, font_size, font_spacing);
            }
        }

        // Draw animating cards on top.
        for (int i = 0; i < num_cards; i += 1)
        {
            Card card = deck[i];
            if (card.is_animating)
            {
                draw_card(card, card_dest_dimensions, texture, 0, font, font_size, font_spacing);
            }
        }

        // Draw deposit blocker.
        // TODO(bkaylor): Rotated card draws in wrong position for a frame (?) on mouse-up drag complete.
        if (board.deposits_are_blocked)
        {
            Card card = *(board.deposit_blocker);
            draw_card(card, card_dest_dimensions, texture, 90.0f, font, font_size, font_spacing);
        }

        // TODO(bkaylor): We should have an option to draw all the hitboxes, for debugging and fine-tuning.

        // Draw selected card.
        if (selected_card && (selected_card != board.deposit_blocker))
        {
            Card card = *selected_card;
            draw_card(card, card_dest_dimensions, texture, 0, font, font_size, font_spacing);
        }

        // Draw FPS.
        /*
        int fps = GetFPS();
        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%d", fps);
        DrawTextEx(font, buffer, (Vector2){20, 20}, font_size, font_spacing, BLACK); 
        */

        // Draw wins.
        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%d wins", win_count);
        DrawTextEx(font, buffer, (Vector2){20, 80}, font_size, font_spacing, BLACK); 

        // void DrawRectangle(int posX, int posY, int width, int height, Color color);
        // void DrawRectangleRec(Rectangle rec, Color color);

        EndDrawing();
    }

    CloseWindow();

    return 0;
}

