#include <stdio.h>
#include <assert.h>

#include "raylib.h"
#include "state.h"
#include "interface.h"

Color channel_color[16] = {RED, GREEN, BLUE, ORANGE, YELLOW, PINK, PURPLE, WHITE, LIGHTGRAY, DARKBLUE, BROWN, DARKPURPLE, LIME, GOLD, DARKBROWN, DARKGRAY};

void interface_init() {
	// Αρχικοποίηση του παραθύρου
	InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Piano roll");
	SetTargetFPS(60);
    InitAudioDevice();

	bool synth_ok = k08midi_synth_init("./assets/GeneralUserGS.sf3"); //Αρχικοποίηση του software synthesizer
    assert(synth_ok);
}

void interface_close() {
	k08midi_synth_note_off_all();
    k08midi_synth_close();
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
	int BlackNoteHeight = 90;
	Color WhiteNoteBackground = {20, 20, 27, 255};
	Color BlackNoteBackground = {255, 255, 255, 10};
	Color PausedBackground = {0,0,0, 150};
	Color WhiteNotePressed = BLUE;
	Color BlackNotePressed = DARKBLUE;
	int recordingIndex = state_recording_index(state);
	int keyOffset = min_clip_key(state, recordingIndex) * (42.0/128);
	

	char whiteKeys[11] = {KEY_A, KEY_S, KEY_D, KEY_F, KEY_G, KEY_H, KEY_J, KEY_K, KEY_L, KEY_SEMICOLON, KEY_APOSTROPHE};
	char blackKeys[11] = {KEY_W, KEY_E, KEY_R, KEY_T, KEY_Y, KEY_U, KEY_I, KEY_O, KEY_P, KEY_LEFT_BRACKET, KEY_RIGHT_BRACKET};
	int whiteIndex = 0; int blackIndex = 0;
	int keyIndex = -1;
	int keyPosX[60];
	int keyType[60] = {0,1,0,1,0,0,1,0,1,0,1,0,0,1,0,1,0,0,1,0,1,0,1,0,0,1,0,1,0,0,1,0,1,0,1,0,0,1,0,1,0,0,1,0,1,0,1,0,0,1,0,1,0,0,1,0,1,0,1,0};

	//Αυτή η λούπα ελέγχει εάν το πρώτο πλήκτρο που μπορεί να πατηθεί είναι μαύρο
	//Εαν είναι, ανεβαζουμε το offset κατα 1 ώστε να είναι λευκό
	for (int i = 0; i < 35 && keyIndex < keyOffset; i++){
		keyIndex++;
		if (i%7 != 2 && i%7 != 6){ //Μαύρο πλήκτρο
			keyIndex++;
			if (keyIndex == keyOffset){
				keyOffset++;
				break;
			}
		}
	}

	//Εύρεση keyPosX άσπρων πλήκτρων
	keyIndex = -1;
	for (int i = 0; i < 35; i++){
		keyIndex++;
		if (i%7 != 0 && i%7 != 3) keyIndex++;
		keyPosX[keyIndex] = (SCREEN_WIDTH / 35.0) * i;
	}

	//Εύρεση keyPosX μαύρων πλήκτρων
	keyIndex = -1;
	for (int i = 0; i < 35; i++){
		keyIndex++;
		if (i%7 != 2 && i%7 != 6){ //Ακολουθεί μαύρο πλήκτρο
			keyIndex++;
			keyPosX[keyIndex] = ((i+1) * (SCREEN_WIDTH / 35.0)) - (BlackNoteWidth / 2); //Πηγαίνουμε στην θέση του επόμενου άσπρου και μετά πάμε πίσω κατά μισό το μήκος του μαύρου πλήκτρου (ώστε να βρεθεί στην μέση του διαχωριστικού)
		}
	}

	DrawRectangle(0, 50, SCREEN_WIDTH, SCREEN_HEIGHT - 50 - WhiteNoteHeight, WhiteNoteBackground); //Οι λωρίδες των άσπρων πλήκτρων

	keyIndex = -1;
	for (int i = 0; i < 35; i++){ //Σχεδίαση λωρίδων μαύρων πλήκτρων
		keyIndex++;
		if (i%7 != 2 && i%7 != 6){
			keyIndex++;
			DrawRectangle(keyPosX[keyIndex], 50, BlackNoteWidth, SCREEN_HEIGHT - 50 - WhiteNoteHeight, BlackNoteBackground);
		}
	}

	//FALLING NOTES
	List fallingNotes = state_displayed_notes(state, 4);
	for (ListNode node = list_first(fallingNotes); node != LIST_EOF; node = list_next(fallingNotes, node)){
		MidiEvent note = list_node_value(fallingNotes, node);
		int fallingSpace = SCREEN_HEIGHT - WhiteNoteHeight - 50;
		float percentageFallen = (state_info(state)->time - note->time) / 4.0 + 1;
		int displayedKey = keyOffset + note->key - min_clip_key(state, recordingIndex);
		if (note->channel != state_playing_channel(state)){ //Η νότα είναι του επόμενου clip, άρα έχει διαφορετικό keyOffset, άρα διαφορετικό displayedKey.
			int newOffset = min_clip_key(state, recordingIndex+1) * (42.0/128); //Υπολογίζουμε εκ νέου το displayedKey με βάση το νέο keyOffset
			keyIndex = -1;
			for (int i = 0; i < 35 && keyIndex < newOffset; i++){
				keyIndex++;
				if (i%7 != 2 && i%7 != 6){ //Μαύρο πλήκτρο
					keyIndex++;
					if (keyIndex == newOffset){
						newOffset++;
						break;
					}
				}
			}
			displayedKey = newOffset + note->key - min_clip_key(state, recordingIndex+1);
		}
		int noteX = keyPosX[displayedKey];
		int noteWidth = keyType[displayedKey] == 0 ? WhiteNoteWidth : BlackNoteWidth;
		
		if (note->velocity == 0){
			MidiEvent noteOn = NULL;
			for (ListNode searchNode = list_first(fallingNotes); searchNode != node; searchNode = list_next(fallingNotes, searchNode)){
				MidiEvent searchNote = list_node_value(fallingNotes, searchNode);
				if (searchNote->key == note->key && searchNote->channel == note->channel) noteOn = searchNote; //Δεν κάνουμε break απο την λουπα επειδή μπορεί να υπάρχει πιο μετα νότα με το ιδιο key και channel
			}
			if (!noteOn){
				DrawRectangle(noteX, 50 + percentageFallen * fallingSpace, noteWidth, (1-percentageFallen) * fallingSpace, channel_color[note->channel]); //Ζωγραφίζουμε την νότα από το noteOff μέχρι τα πλήκτρα
			}
		} else{
			MidiEvent noteOff = NULL;
			for (ListNode searchNode = list_next(fallingNotes, node); searchNode != LIST_EOF; searchNode = list_next(fallingNotes, searchNode)){
				MidiEvent searchEvent = list_node_value(fallingNotes, searchNode);
				if (searchEvent->channel == note->channel && searchEvent->key == note->key && searchEvent->velocity == 0){
					noteOff = searchEvent;
					break;
				}
			}
			if (noteOff){
				float noteDuration = noteOff->time - note->time;
				percentageFallen = (state_info(state)->time - noteOff->time) / 4.0 + 1;
				DrawRectangle(noteX, 50 + percentageFallen * fallingSpace, noteWidth, (noteDuration/4) * fallingSpace, channel_color[note->channel]);
			} else{
				DrawRectangle(noteX, 50, noteWidth, percentageFallen * fallingSpace, channel_color[note->channel]);
			}
		}
	}

	keyIndex = -1;
	for (int i = 0; i < 35; i++){ //Σχεδιασμός άσπρων πλήκτρων
		keyIndex++;
		if (i% 7 != 0 && i%7 != 3) keyIndex++; //Περάσαμε μια μαύρη νότα
		int endX = (SCREEN_WIDTH / 35.0) * (i+1);
		int currentKeyWidth = endX - keyPosX[keyIndex];
		DrawRectangle(keyPosX[keyIndex], SCREEN_HEIGHT - WhiteNoteHeight, currentKeyWidth, WhiteNoteHeight, WHITE); //Ασπρο πλήκτρο
		DrawLine((SCREEN_WIDTH / 35.0) * (i+1), SCREEN_HEIGHT, (SCREEN_WIDTH / 35.0) * (i+1), SCREEN_HEIGHT - WhiteNoteHeight, DARKGRAY); //Διαχωριστικά

		if (keyIndex >= keyOffset && keyIndex < keyOffset + 22 && whiteIndex < 11){
			if (IsKeyDown(whiteKeys[whiteIndex]) && !state_info(state)->paused) DrawRectangle(keyPosX[keyIndex], SCREEN_HEIGHT - WhiteNoteHeight, currentKeyWidth, WhiteNoteHeight, WhiteNotePressed); //Ασπρο ενεργό πλήκτρο
			DrawText(TextFormat("%c", whiteKeys[whiteIndex]), keyPosX[keyIndex] + WhiteNoteWidth/2 - MeasureText(TextFormat("%c", whiteKeys[whiteIndex]), 15) / 2, SCREEN_HEIGHT - WhiteNoteHeight/4, 15, BLACK);
			whiteIndex++;
		}
	}

	keyIndex = -1;
	for (int i = 0; i < 35; i++){ //Σχεδιασμός μαύρων πλήκτρων
		keyIndex++;
		if (i% 7 != 2 && i%7 != 6){ //Μαύρο πλήκτρο
			keyIndex++;
			DrawRectangle(keyPosX[keyIndex], SCREEN_HEIGHT - WhiteNoteHeight, BlackNoteWidth, BlackNoteHeight, BLACK); //Μαύρο πλήκτρο
			if (keyIndex >= keyOffset && keyIndex < keyOffset + 22 && blackIndex < 11){
				if (IsKeyDown(blackKeys[blackIndex]) && !state_info(state)->paused) DrawRectangle(keyPosX[keyIndex], SCREEN_HEIGHT - WhiteNoteHeight, BlackNoteWidth, BlackNoteHeight, BlackNotePressed); //Μαύρο ενεργό πλήκτρο
				DrawText(TextFormat("%c", blackKeys[blackIndex]), keyPosX[keyIndex] + BlackNoteWidth/2 - MeasureText(TextFormat("%c", blackKeys[blackIndex]),15) / 2, SCREEN_HEIGHT - WhiteNoteHeight + BlackNoteHeight/1.3, 15, WHITE);
				blackIndex++;
			}
		} else{
			//Δεν υπάρχει μαύρο πλήκτρο εδώ, προσπερνάμε το αντίστοιχο γράμμα
			if (keyIndex >= keyOffset && keyIndex < keyOffset + 22) blackIndex++;
		}
	}

	//----TOP BAR----//
	DrawRectangle(0,0,SCREEN_WIDTH, 50, BLACK); //Main
	DrawRectangle(0, 50, SCREEN_WIDTH, 3, DARKGRAY); //Bottom outline
	DrawText(TextFormat("Time: %.1f", state_info(state)->time),20, 15, 20, WHITE); //Time
	DrawText(TextFormat("Level %d", state_info(state)->level),150, 15, 20, GOLD); //Level
	Color minAccCol = state_info(state)->accuracy > get_min_accuracy(state) ? GREEN : RED;
	DrawText(TextFormat("Min. Acc: %.2f%%", 100*get_min_accuracy(state)),250, 15, 20, minAccCol); //Min Accuracy
	DrawText(TextFormat("Acc: %.1f%%", state_info(state)->accuracy * 100),SCREEN_WIDTH - 220, 15, 20, WHITE); //Accuracy
	DrawFPS(SCREEN_WIDTH - 100, 15); //FPS


	//----PAUSED / GAME OVER SCREEN----//
	if (state_info(state)->game_over){
		DrawRectangle(0,0, SCREEN_WIDTH, SCREEN_HEIGHT, PausedBackground);
		DrawText("GAME OVER", SCREEN_WIDTH/2 - MeasureText("GAME OVER", 60)/2, 200, 60, WHITE);
		DrawText("PRESS SPACE TO RESTART", SCREEN_WIDTH/2 - MeasureText("PRESS SPACE TO RESTART", 30)/2, 280, 30, WHITE);
	} else if (state_info(state)->paused){
		DrawRectangle(0,0, SCREEN_WIDTH, SCREEN_HEIGHT, PausedBackground);
		DrawText("PAUSED", SCREEN_WIDTH/2 - MeasureText("PAUSED", 60)/2, 200, 60, WHITE);
		DrawText("SPACE: Resume/Pause", SCREEN_WIDTH/2 - MeasureText("SPACE: Resume/Pause", 30)/2, 280, 30, WHITE);
		DrawText("BACKSPACE: Restart", SCREEN_WIDTH/2 - MeasureText("BACKSPACE: Restart", 30)/2, 330, 30, WHITE);
	}


	//----PLAYBACK----//
	if (!state_info(state)->paused && !state_info(state)->game_over){
		List playbackList = state_playback_events(state, GetFrameTime());
		for (ListNode node = list_first(playbackList); node != LIST_EOF; node = list_next(playbackList, node)){
			MidiEvent event = list_node_value(playbackList, node);
			switch (event->type) {
				case MIDI_NOTE:
					k08midi_synth_note(event->channel, event->key, event->velocity);
					break;

				case MIDI_CONTROL_CHANGE:
					k08midi_synth_set_control(event->channel, event->control, event->control_value);
					break;

				case MIDI_PROGRAM_CHANGE:
					// Τα drums δεν ρυθμίζονται από το program number, όπως τα περισσότερα όργανα,
					// αλλά βρίσκονται από σύμβαση στο channel 10 (id 9).
					k08midi_synth_set_program(event->channel, event->program, event->channel == 9);
					break;

				default:
					break;
			}
		}
	}

	EndDrawing();
}
