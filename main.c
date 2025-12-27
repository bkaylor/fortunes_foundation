
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "include/raylib.h"

// TODO(bkaylor): Green, Red, Gold, Blue. Tarots are Black w/ gold lettering.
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

struct Card 
{
    int id;
    Suit suit;
    Rank rank;
    Vector2 position;
    bool is_draggable;
    int stack_id;
};
typedef struct Card Card;

struct Stack
{
    int stack_id;
    int height;
    int max_height;
    int start_height;
    Card *cards[20];
};
typedef struct Stack Stack;

struct Board
{
    int stack_count;
    Stack stacks[11];

    int deposit_count;
    Stack deposits[4];

    int tarot_deposit_count;
    Stack tarot_deposits[2];
};
typedef struct Board Board; 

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

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    Vector2 window_size = {1920, 1080};
    InitWindow((int)window_size.x, (int)window_size.y, "raylib example");
    Font font = LoadFont("Constantia.ttf");
    SetTargetFPS(144);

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

    Vector2 drag_point = {
        0.0f, 
        0.0f
    };

    // TODO(bkaylor): Fortune's Foundation board.
    // Setup deck.
    int num_cards = 70; // 52 + 22
    Card deck[70];
    fill_deck(deck);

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
    board.stack_count = 11;
    for (int i = 0; i < board.stack_count; i += 1)
    {
        board.stacks[i].stack_id = i;
        board.stacks[i].height = 0;
        board.stacks[i].max_height = 15;
        board.stacks[i].start_height = 7;
    }
    board.deposit_count = 4;
    for (int i = 0; i < board.deposit_count; i += 1)
    {
        board.deposits[i] = (Stack){
            .stack_id = board.stack_count + i,
            .height = 0,
            .max_height = 13,
            .start_height = 1,
        };
    }
    board.tarot_deposit_count = 2;
    for (int i = 0; i < board.tarot_deposit_count; i += 1)
    {
        board.tarot_deposits[i] = (Stack){
            .stack_id = board.stack_count + board.deposit_count + i,
            .height = 0,
            .max_height = 22,
            .start_height = 0,
        };
    }

    bool first_time = true;
    while (!WindowShouldClose())
    {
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
        mouse_is_down = IsMouseButtonDown(0);

        if (first_time || IsKeyPressed(KEY_R))
        {
            shuffle_deck(deck);

            // Reset stacks
            for (int i = 0; i < board.stack_count; i += 1)
            {
                Stack *stack = &board.stacks[i]; 
                stack->height = 0;
            }

            // Deposit Aces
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

            first_time = false;
        }

        //
        // Update.
        //
        // void SetRandomSeed(unsigned int seed);
        // int GetRandomValue(int min, int max);

        // Update positions for all cards.
        int stack_padding = 15;
        Vector2 stack_deltas = {
            .x = card_dest_dimensions.x + stack_padding,
            .y = 20 * card_scale,
        };
        Vector2 board_dimensions = {
            .x = stack_deltas.x*board.stack_count,
            .y = stack_deltas.y*board.stacks[0].max_height,
        };
        Vector2 board_origin = {
            .x = window_size.x/2 - board_dimensions.x/2,
            .y = window_size.y/2 - board_dimensions.y/2,
        };

        for (int i = 0; i < board.stack_count; i += 1)
        {
            Stack *stack = &board.stacks[i]; 
            for (int j = 0; j < stack->height; j += 1)
            {
                Card *card = stack->cards[j];
                if (!selected_card || card->id != selected_card->id)
                {
                    card->position = (Vector2){
                        .x = board_origin.x + (i * stack_deltas.x),
                        .y = board_origin.y + (j * stack_deltas.y),
                    };

                    // TODO(bkaylor): Handle dragging stacks.
                    card->is_draggable = (j == stack->height-1);
                }
            }
        }

        for (int i = 0; i < board.deposit_count; i += 1)
        {
            Stack *deposit = &board.deposits[i];
            for (int j = 0; j < deposit->height; j += 1)
            {
                Card *card = deposit->cards[j];
                card->position = (Vector2){
                    .x = board_origin.x + ((board.stack_count-(4-i))*stack_deltas.x),
                    .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
                };
            }
        }

        {
            Stack *deposit = &board.tarot_deposits[0];
            for (int j = 0; j < deposit->height; j += 1)
            {
                Card *card = deposit->cards[j];
                card->position = (Vector2){
                    .x = board_origin.x + (j * 2),
                    .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
                };
            }
        }

        {
            Stack *deposit = &board.tarot_deposits[1];
            for (int j = 0; j < deposit->height; j += 1)
            {
                Card *card = deposit->cards[j];
                card->position = (Vector2){
                    .x = board_origin.x + (stack_deltas.x * 4) - (j * 2),
                    .y = board_origin.y - (card_dest_dimensions.y + stack_deltas.y),
                };
            }
        }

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
                    if (c->is_draggable)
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

                if (selected_card)
                {
                    card_is_being_dragged = mouse_is_down;
                    drag_point = (Vector2){
                        .x = mouse_position.x - selected_card->position.x,
                        .y = mouse_position.y - selected_card->position.y,
                    };
                }
            }
        }
        else // Mouse is up
        {
            if (card_is_being_dragged)
            {
                // Handle card release. Check against target rects.
                // One target rect for each stack.
                // TODO(bkaylor): Improve stack target rects.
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
                            .x = last_card->position.x,
                            .y = last_card->position.y,
                            .width = 50.0f,
                            .height = 50.0f,
                        };

                        can_place = (last_card->suit == selected_card->suit && 
                           (abs(last_card->rank - selected_card->rank) == 1));
                    }
                    else // Dropping onto empty stack
                    {
                        stack_target_rect = (Rectangle){
                            .x = board_origin.x + (i * (stack_deltas.x + stack_padding)),
                            .y = board_origin.y,
                            .width = 50.0f,
                            .height = 50.0f,
                        };

                        can_place = true;
                    }

                    bool card_is_over_stack = CheckCollisionPointRec(selected_card->position, stack_target_rect);
                    if (card_is_over_stack && can_place)
                    {
                        // Move selected card to this stack.
                        int old_stack_id = selected_card->stack_id;
                        board.stacks[old_stack_id].height -= 1;

                        selected_card->stack_id = i; 
                        stack->cards[stack->height] = selected_card;
                        stack->height += 1;
                        break;
                    }
                }

                // TODO(bkaylor): Four target rects for deposits.
                // TODO(bkaylor): Two target rects for tarot deposits.
                for (int i = 0; i < board.deposit_count; i += 1)
                {
                    Stack *deposit = &board.deposits[i]; 
                    Rectangle deposit_target_rect = {0};

                    Card *last_card = deposit->cards[deposit->height-1];
                    deposit_target_rect = (Rectangle){
                        .x = last_card->position.x,
                        .y = last_card->position.y,
                        .width = 50.0f,
                        .height = 50.0f,
                    };

                    bool can_place = (last_card->suit == selected_card->suit && 
                       (abs(last_card->rank - selected_card->rank) == 1));

                    bool card_is_over_deposit = CheckCollisionPointRec(selected_card->position, deposit_target_rect);
                    if (card_is_over_deposit && can_place)
                    {
                        // Move selected card to this deposit.
                        int old_stack_id = selected_card->stack_id;
                        board.stacks[old_stack_id].height -= 1;

                        selected_card->stack_id = board.stack_count + i; 
                        deposit->cards[deposit->height] = selected_card;
                        deposit->height += 1;
                        break;
                    }
                }

                // TODO(bkaylor): One target rect for free space.

                card_is_being_dragged = false;
                selected_card = NULL;
            }
        }

        // Check for exposed cards to automove.
        // TODO(bkaylor): Get list of cards to automove, do them all.
        {
            for (int i = 0; i < board.stack_count; i += 1)
            {
                Stack *stack = &board.stacks[i];
                if (stack->height > 0)
                {
                    Card *last_card = stack->cards[stack->height-1];
                    if (last_card->suit == TAROT && (last_card->rank == 0 || last_card->rank == 21))
                    {
                        // Move card to a tarot deposit.
                        Stack *tarot_deposit = &board.tarot_deposits[last_card->rank == 0 ? 0 : 1];
                        stack->height -= 1;

                        last_card->stack_id = board.stack_count + board.deposit_count;
                        tarot_deposit->cards[tarot_deposit->height] = last_card;
                        tarot_deposit->height += 1;
                    }
                }
            }
        }

        // Sort the cards by Y coordinate, so they draw in the right order.
        // Card render_deck[52];
        // memcpy(render_deck, deck, sizeof(deck));
        // qsort(render_deck, num_cards, sizeof(Card), compare_cards);

        //
        // Render.
        //
        // TODO(bkaylor): Card interpolation animations.
        BeginDrawing();
        
        ClearBackground(RAYWHITE);

        // Draw title.
        char *text = "Fortune's Foundation";
        float font_size = 32.0f;
        float font_spacing = 0.0f;
        Vector2 text_rect = MeasureTextEx(font, text, font_size, font_spacing);
        Vector2 text_position = {
            .x = (window_size.x/2) - (text_rect.x/2),
            .y = 20,
        };
        DrawTextEx(font, text, text_position, font_size, font_spacing, BLACK); 
        
        // Draw deposits.
        for (int i = 0; i < board.deposit_count; i += 1)
        {
            Stack *deposit = &board.deposits[i];

            Card card = *(deposit->cards[deposit->height-1]);
            Rectangle source = get_card_rec(card);
            Rectangle dest = {
                .x = card.position.x,
                .y = card.position.y,
                .width = card_dest_dimensions.x,
                .height = card_dest_dimensions.y,
            };
            DrawTexturePro(texture, source, dest, (Vector2){0, 0}, 0, RAYWHITE);
        }

        // Draw tarot deposits.
        {
            Stack *deposit = &board.tarot_deposits[0];
            if (deposit->height > 0)
            {
                for (int j = 0; j < deposit->height; j += 1)
                {
                    Card card = *(deposit->cards[j]);
                    Rectangle source = get_card_rec(card);
                    Rectangle dest = {
                        .x = card.position.x,
                        .y = card.position.y,
                        .width = card_dest_dimensions.x,
                        .height = card_dest_dimensions.y,
                    };
                    DrawTexturePro(texture, source, dest, (Vector2){0, 0}, 0, RAYWHITE);

                    // For tarot cards, also draw the number 0-21.
                    if (card.suit == TAROT)
                    {
                        char buffer[20];
                        snprintf(buffer, sizeof(buffer), "%d", card.rank);
                        Vector2 card_text_position = (Vector2){card.position.x + 28, card.position.y + 8};
                        DrawTextEx(font, buffer, card_text_position, font_size, font_spacing, BLACK); 
                    }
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
                    Rectangle source = get_card_rec(card);
                    Rectangle dest = {
                        .x = card.position.x + (j * 3),
                        .y = card.position.y,
                        .width = card_dest_dimensions.x,
                        .height = card_dest_dimensions.y,
                    };
                    DrawTexturePro(texture, source, dest, (Vector2){0, 0}, 0, RAYWHITE);

                    // For tarot cards, also draw the number 0-21.
                    if (card.suit == TAROT)
                    {
                        char buffer[20];
                        snprintf(buffer, sizeof(buffer), "%d", card.rank);
                        Vector2 card_text_position = (Vector2){card.position.x + 28, card.position.y + 8};
                        DrawTextEx(font, buffer, card_text_position, font_size, font_spacing, BLACK); 
                    }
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
                Rectangle source = get_card_rec(card);
                Rectangle dest = {
                    .x = card.position.x,
                    .y = card.position.y,
                    .width = card_dest_dimensions.x,
                    .height = card_dest_dimensions.y,
                };
                DrawTexturePro(texture, source, dest, (Vector2){0, 0}, 0, RAYWHITE);

                // For tarot cards, also draw the number 0-21.
                if (card.suit == TAROT)
                {
                    char buffer[20];
                    snprintf(buffer, sizeof(buffer), "%d", card.rank);
                    Vector2 card_text_position = (Vector2){card.position.x + 28, card.position.y + 8};
                    DrawTextEx(font, buffer, card_text_position, font_size, font_spacing, BLACK); 
                }
            }
        }

        // Draw selected card.
        if (selected_card)
        {
            Card card = *selected_card;
            Rectangle source = get_card_rec(card);
            Rectangle dest = {
                .x = card.position.x,
                .y = card.position.y,
                .width = card_dest_dimensions.x,
                .height = card_dest_dimensions.y,
            };
            DrawTexturePro(texture, source, dest, (Vector2){0, 0}, 0, RAYWHITE);

            // For tarot cards, also draw the number 0-21.
            if (card.suit == TAROT)
            {
                char buffer[20];
                snprintf(buffer, sizeof(buffer), "%d", card.rank);
                Vector2 card_text_position = (Vector2){card.position.x + 28, card.position.y + 8};
                DrawTextEx(font, buffer, card_text_position, font_size, font_spacing, BLACK); 
            }
        }

        // Draw FPS.
        int fps = GetFPS();
        char buffer[20];
        snprintf(buffer, sizeof(buffer), "%d", fps);
        DrawTextEx(font, buffer, (Vector2){20, 20}, font_size, font_spacing, BLACK); 

        // void DrawRectangle(int posX, int posY, int width, int height, Color color);
        // void DrawRectangleRec(Rectangle rec, Color color);

        EndDrawing();
    }

    CloseWindow();

    return 0;
}
