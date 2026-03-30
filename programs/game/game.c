#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

#include "state.h"
#include "raylib.h"
#include "k08midi.h"
#include "ADTList.h"
#include "interface.h"

State state;
KeyState ks;

//Zig Zag key pattern όπως στο demo
int keys[23] = {KEY_A, KEY_W, KEY_S, KEY_E, KEY_D, KEY_R, KEY_F, KEY_T, KEY_G, KEY_Y, KEY_H, KEY_U, KEY_J, KEY_I, KEY_K, KEY_O, KEY_L, KEY_P, KEY_SEMICOLON, KEY_LEFT_BRACKET, KEY_APOSTROPHE, KEY_RIGHT_BRACKET, KEY_BACKSLASH};
int midi_notes[23] = {60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82};
int total_notes = 23;

void update() {
	ks->n = IsKeyPressed(KEY_N);
	ks->space = IsKeyPressed(KEY_SPACE);

	//Καταγραφή των πλήκτρων που πατήθηκαν (ή αφέθηκαν) σε αυτο το frame
	for (int i = 0; i < total_notes; i++){
		int note = midi_notes[i];
		int key = keys[i];

		if (IsKeyPressed(key)) { //Μόλις πατήθηκε
            ks->changed_keys[note] = 1;
            ks->active_keys[note] = 100;
        } else if (IsKeyDown(key)){ //Είναι πατημένο κάτω
			ks->changed_keys[note] = -1;
		} else if (IsKeyReleased(key)){ //Μόλις αφέθηκε
            ks->changed_keys[note] = 1;
            ks->active_keys[note] = 0;
        } else{
			ks->changed_keys[note] = -1;
		}
	}

	state_update(state, ks, GetFrameTime());
	interface_draw_frame(state);
}

int main() {
	interface_init();
	state = state_create("../midi/assets/back-to-black.mid");
	ks = malloc(sizeof(*ks));
	//Αρχικοποίηση του keyboard input
	
	ks->n = false;
	ks->space = false;

	for (int i = 0; i < 128; i++){
		ks->changed_keys[i] = -1;
		ks->active_keys[i] = 0;
	}

	// Η κλήση αυτή καλεί συνεχόμενα την update μέχρι ο χρήστης να κλείσει το παράθυρο
	start_main_loop(update);

	interface_close();

	state_destroy(state);
	free(ks);
	return 0;
}