#include "raylib.h"
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

#define WIDTH 1280
#define HEIGHT 720

#define BIRD_SIZE 50

#define DEFAULT_MODE PRESS_START

#define PIPEBUFFER_SIZE 10
#define PIPEOFFSET_MIN 400
#define PIPEOFFSET_MAX 700
#define PIPEOPENING_MIN BIRD_SIZE * 2
#define PIPEOPENING_MAX BIRD_SIZE * 4

Texture2D grassTexture;

enum GameState {
    PRESS_START,
    GAME,
    DEBUG_PIPE_DRAW
} gameState = DEFAULT_MODE;

void drawSquare(int posX, int posY, int size, Color color) {
    DrawRectangle(posX, posY, size, size, color);
}

void drawSquareCentered(int posX, int posY, int size, float rotation, Color color) {
    DrawRectanglePro((Rectangle){posX - size / 2, posY - size / 2, size, size}, 
                     (Vector2){size/2, size/2}, rotation, color);
}

void drawTextureCentered(int posX, int posY, int size, Texture2D texture, float rotation) {
    DrawTexturePro(texture, (Rectangle){0, 0, (float)texture.width, (float)texture.height},
        (Rectangle){posX - size / 2, posY - size / 2, size, size}, (Vector2){size/2, size/2}, rotation, WHITE);
}

struct PipeBarrier {
    double x;
    double openingY;
    double openingSize;
    double width;

    bool accounted;
};

struct PipeBarrier pipeBuffer[PIPEBUFFER_SIZE];

struct Bird {
    double x;
    double y;
    double velY;
    int size;
    Texture2D texture;

    int score;
};

struct PipeBarrier createRandomPipeBarrier(double x) {
    return (struct PipeBarrier){x, 
        GetRandomValue(20, HEIGHT - 20), 
        GetRandomValue(PIPEOPENING_MIN, PIPEOPENING_MAX), 
        BIRD_SIZE * 2,
        false};
}

void initPipes(struct PipeBarrier pipeBuffer[]) {
    double nextX = WIDTH;

    for (int i = 0; i < PIPEBUFFER_SIZE; i++) {
        pipeBuffer[i] = createRandomPipeBarrier(nextX);
        nextX += GetRandomValue(PIPEOFFSET_MIN, PIPEOFFSET_MAX);
    }
}

void resetGame(struct Bird* bird, struct PipeBarrier pipeBuffer[]) {
    bird->size = BIRD_SIZE;
    bird->x = WIDTH / 2;
    bird->y = HEIGHT / 2;

    bird->velY = 0;
    
    bird->score = 0;

    gameState = DEFAULT_MODE;
    initPipes(pipeBuffer);
}

void drawBird(struct Bird* bird) {
    drawSquareCentered(bird->x, bird->y, bird->size, bird->velY, RED);
    drawTextureCentered(bird->x, bird->y, bird->size, bird->texture, bird->velY);
}

void updateBird(struct Bird* bird) {
    if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
        bird->velY = -300 * GetFrameTime();
    }
    else {
        bird->velY += 15 * GetFrameTime();
    }
    
    bird->y += bird->velY;

    if (bird->y < 0 || bird->y > HEIGHT) {
        resetGame(bird, pipeBuffer);
    }
}

void drawUi(struct Bird* bird) {
    // Velocity
    char buf[30];
    snprintf(buf, 10, "%f", bird->velY);
    DrawText(buf, 100, 20, 24, RED);

    // Score
    snprintf(buf, 30, "Score: %d", bird->score);
    DrawText(buf, WIDTH - 150, 20, 24, RED);
}

void drawPipes(struct PipeBarrier pipeBuffer[]) {
    Rectangle grassSource = (Rectangle){0, 0, grassTexture.width, grassTexture.height};
    for (int i = 0; i < PIPEBUFFER_SIZE; i++) {
        // Lower pipe
        DrawRectangle(pipeBuffer[i].x - pipeBuffer[i].width / 2, 
             pipeBuffer[i].openingY + pipeBuffer[i].openingSize / 2,
             pipeBuffer[i].width, HEIGHT - pipeBuffer[i].openingY, GRAY);
        DrawTexturePro(grassTexture, grassSource, 
            (Rectangle){pipeBuffer[i].x - pipeBuffer[i].width / 2, 
                        pipeBuffer[i].openingY + pipeBuffer[i].openingSize / 2,
                        pipeBuffer[i].width, HEIGHT - pipeBuffer[i].openingY},
            (Vector2){0,0}, 0.0f, WHITE);

        // Upper pipe
        DrawRectangle(pipeBuffer[i].x - pipeBuffer[i].width / 2, 
            0, pipeBuffer[i].width, pipeBuffer[i].openingY - pipeBuffer[i].openingSize / 2, GRAY);
        DrawTexturePro(grassTexture, grassSource, 
            (Rectangle){pipeBuffer[i].x - pipeBuffer[i].width / 2, 
                        0, pipeBuffer[i].width, pipeBuffer[i].openingY - pipeBuffer[i].openingSize / 2},
            (Vector2){0,0}, 0.0f, WHITE);
    }
}

int debugPipesRemoved = 0;

bool checkCollision(struct Bird* bird, struct PipeBarrier* pipeBarrier) {
    // General collision (if whole pipe was solid from top to bottom)
    double x = pipeBarrier->x - pipeBarrier->width / 2;
    if (!(bird->x >= x && bird->x <= x + pipeBarrier->width)) {
        return false;
    }

    // Check if inside the gap
    double y = pipeBarrier->openingY - pipeBarrier->openingSize / 2;
    if (bird->y >= y && bird->y <= y + pipeBarrier->openingSize) {
        return false;
    }

    // Inside upper or lower
    return true;
}

void updatePipes(struct PipeBarrier pipeBuffer[], struct Bird* bird) {
    for (int i = 0; i < PIPEBUFFER_SIZE; i++) {
        pipeBuffer[i].x -= 200 * GetFrameTime();

        if (checkCollision(bird, &pipeBuffer[i])) {
            resetGame(bird, pipeBuffer);
            break;
        }

        if (!pipeBuffer[i].accounted && pipeBuffer[i].x < bird->x) {
            bird->score++;
            pipeBuffer[i].accounted = true;
        }
    }

    if (pipeBuffer[0].x < -BIRD_SIZE * 4) {
        // Shift pipes, create a new one
        for (int i = 1; i < PIPEBUFFER_SIZE; i++) {
            pipeBuffer[i - 1] = pipeBuffer[i];
        }

        pipeBuffer[PIPEBUFFER_SIZE - 1] = createRandomPipeBarrier(pipeBuffer[PIPEBUFFER_SIZE - 2].x + GetRandomValue(PIPEOFFSET_MIN, PIPEOFFSET_MAX));

        debugPipesRemoved++;
    }
}

float startRectRotation = 0;

int main(void) {
    InitWindow(WIDTH, HEIGHT, "flappy-switch");

    Texture2D birdTexture = LoadTexture("romfs:/resources/svechka.png");
    grassTexture = LoadTexture("romfs:/resources/grass.png");

    SetTargetFPS(60);

    struct Bird bird;
    bird.texture = birdTexture;
    resetGame(&bird, pipeBuffer);

    while (!WindowShouldClose()) {
        BeginDrawing();
            switch (gameState) {
                case PRESS_START:
                    ClearBackground(RAYWHITE);
                    DrawRectanglePro((struct Rectangle){WIDTH / 2, HEIGHT / 2, BIRD_SIZE, BIRD_SIZE},
                        (struct Vector2){BIRD_SIZE / 2, BIRD_SIZE / 2}, startRectRotation, RED);
                    startRectRotation += 3;
                    

                    const char* text = "Meowy Cat";
                    int textWidth = MeasureText(text, 72);
                    DrawText("Meowy Cat", WIDTH / 2 - textWidth / 2, 100, 72, RED);
                    text = "Prexx X to start";
                    textWidth = MeasureText(text, 36);
                    DrawText("Press X to start", WIDTH / 2 - textWidth / 2, HEIGHT / 2 + 300, 36, RED);

                    if (IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
                        gameState = GAME;
                    }
                    break;

                case GAME:
                    ClearBackground(RAYWHITE);
                    updateBird(&bird);
                    drawBird(&bird);
                    updatePipes(pipeBuffer, &bird);
                    drawPipes(pipeBuffer);

                    drawUi(&bird);
                    break;

                case DEBUG_PIPE_DRAW:
                    ClearBackground(RAYWHITE);
                    updatePipes(pipeBuffer, &bird);
                    drawPipes(pipeBuffer);

                    char buf[30];
                    snprintf(buf, 30, "Pipes removed: %d", debugPipesRemoved);
                    DrawText(buf, 50, 50, 24, RED);
                    break;
            }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}