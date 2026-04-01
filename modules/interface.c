#include "raylib.h"

#include "state.h"
#include "interface.h"

// Assets



void interface_init() {
	// Αρχικοποίηση του παραθύρου
	InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Piano roll");
	SetTargetFPS(60);
    InitAudioDevice();

	// Φόρτωση εικόνων και ήχων

}

void interface_close() {
	CloseAudioDevice();
	CloseWindow();
}

// Draw game (one frame)
void interface_draw_frame(State state) {
	BeginDrawing();

	// Καθαρισμός, θα τα σχεδιάσουμε όλα από την αρχή
	ClearBackground(RAYWHITE);

	//----PIANO----//
	int WhiteNoteWidth = SCREEN_WIDTH / 35.0;
	int WhiteNoteHeight = 150;
	int BlackNoteWidth = SCREEN_WIDTH / 65.0;
	int BlackNoteHeight = 100;
	Color WhiteNoteBackground = {20, 20, 27, 255};
	Color BlackNoteBackground = {255, 255, 255, 10};
	Color PausedBackground = {0,0,0, 150};

	for (int i = 0; i < 35; i++){ //Άσπρες νότες
		int startX = (SCREEN_WIDTH / 35.0) * i;
		int endX = (SCREEN_WIDTH / 35.0) * (i-1);
		int currentKeyWidth = endX - startX;
		DrawRectangle(startX, SCREEN_HEIGHT - WhiteNoteHeight, currentKeyWidth, WhiteNoteHeight, WHITE); //Ασπρο πλήκτρο
		DrawLine(startX, SCREEN_HEIGHT, startX, SCREEN_HEIGHT - WhiteNoteHeight, DARKGRAY); //Διαχωριστικά
		DrawRectangle(WhiteNoteWidth * i, 50, WhiteNoteWidth, SCREEN_HEIGHT - 50 - WhiteNoteHeight, WhiteNoteBackground); //Πάνω λωρίδα
	}

	for (int i = 0; i < 34; i++) {
        if (i%7 == 2 || i%7 == 6) continue; // Μόνο σε αυτά τα σημεία δεν έχει μαύρα πλήκτρα

        int blackX = ((i + 1) * (SCREEN_WIDTH / 35.0)) - (BlackNoteWidth / 2); //Πηγαίνουμε στην θέση του επόμενου άσπρου και μετά πάμε πίσω κατά μισό το μήκος του μαύρου πλήκτρου (ώστε να βρεθεί στην μέση του διαχωριστικού)  

        DrawRectangle(blackX, SCREEN_HEIGHT - WhiteNoteHeight, BlackNoteWidth, BlackNoteHeight, BLACK); //Μαύρο πλήκτρο
        DrawRectangle(blackX, 50, BlackNoteWidth, SCREEN_HEIGHT - 50 - WhiteNoteHeight, BlackNoteBackground); //Πάνω λωρίδα
    }

	//----TOP BAR----//
	DrawRectangle(0,0,SCREEN_WIDTH, 50, BLACK); //Main
	DrawRectangle(0, 50, SCREEN_WIDTH, 3, DARKGRAY); //Bottom outline
	DrawText(TextFormat("Time: %.1f", state_info(state)->time),20, 15, 20, WHITE);
	DrawFPS(SCREEN_WIDTH - 100, 15);


	//----PAUSED SCREEN----//
	if (state_info(state)->paused){
		DrawRectangle(0,0, SCREEN_WIDTH, SCREEN_HEIGHT, PausedBackground);
		DrawText("PAUSED", SCREEN_WIDTH/2 - MeasureText("PAUSED", 60)/2, 200, 60, WHITE);
		DrawText("SPACE: Resume/Pause", SCREEN_WIDTH/2 - MeasureText("SPACE: Resume/Pause", 30)/2, 280, 30, WHITE);
		DrawText("BACKSPACE: Restart", SCREEN_WIDTH/2 - MeasureText("BACKSPACE: Restart", 30)/2, 330, 30, WHITE);
	}

	EndDrawing();
}
