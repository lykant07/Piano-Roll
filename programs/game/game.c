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
int whiteKeys[11] = {KEY_A, KEY_S, KEY_D, KEY_F, KEY_G, KEY_H, KEY_J, KEY_K, KEY_L, KEY_SEMICOLON, KEY_APOSTROPHE};
int blackKeys[11] = {KEY_W, KEY_E, KEY_R, KEY_T, KEY_Y, KEY_U, KEY_I, KEY_O, KEY_P, KEY_LEFT_BRACKET, KEY_RIGHT_BRACKET};

void update() {
	ks->n = IsKeyPressed(KEY_N);
	ks->space = IsKeyPressed(KEY_SPACE);

	int recordingIndex = state_recording_index(state);
	int keys[22]; //Η σειρά των pc keys με βάση το κομμάτι του piano που αξιοποιείται
	int startingKey = min_clip_key(state, recordingIndex) * (42.0/128); //Το πιο μικρό πλήκτρο του εικονικού πιάνου που μπορεί να πατηθεί
	int realMinKey = min_clip_key(state, recordingIndex);
	int whiteIndex = 0; int blackIndex = 0;

	//Αυτή η λούπα ελέγχει εάν το πρώτο πλήκτρο που μπορεί να πατηθεί είναι μαύρο
	//Εαν είναι, ανεβαζουμε το startingKey κατα 1 ώστε να είναι λευκό
	int keyIndex = -1;
	for (int i = 0; i < 35 && keyIndex < startingKey; i++){
		keyIndex++;
		if (i%7 != 2 && i%7 != 6){ //Μαύρο πλήκτρο
			keyIndex++;
			if (keyIndex == startingKey){
				startingKey++;
				break;
			}
		}
	}

	//Εύρεση των πλήκτρων που μπορούν να πατηθούν (εξαιρούμε τα γράμματα στο blackKeys που δεν υπάρχουν)
	keyIndex = -1;
	int keysSaved = 0;
	for (int i = 0; i < 35 && keyIndex < startingKey + 22; i++){
		keyIndex++; //Άσπρο πλήκτρο
		if (keyIndex >= startingKey && keyIndex < startingKey + 22){
			keys[keysSaved++] = whiteKeys[whiteIndex++];
		}
		if (i % 7 != 2 && i % 7 != 6){ //Ακολουθεί μαύρο key
			keyIndex++;
			if (keyIndex >= startingKey && keyIndex < startingKey + 22){
				keys[keysSaved++] = blackKeys[blackIndex++];
			}
		} else{
			if (keyIndex >= startingKey && keyIndex < startingKey + 22){
				//Δεν υπάρχει μαύρο πλήκτρο εδώ, προσπερνάμε το αντίστοιχο γράμμα
				blackIndex++;
			}
		}
	}

	//Καταγραφή των πλήκτρων που πατήθηκαν (ή αφέθηκαν) σε αυτο το frame
	for (int i = realMinKey; i < realMinKey + keysSaved; i++){
		int key = keys[i - realMinKey];
		if (IsKeyPressed(key)) { //Μόλις πατήθηκε
            ks->changed_keys[i] = 1;
            ks->active_keys[i] = 100;
			k08midi_synth_note(state_playing_channel(state), i, 100);
        } else if (IsKeyDown(key)){ //Είναι πατημένο κάτω
			ks->changed_keys[i] = -1;
		} else if (IsKeyReleased(key)){ //Μόλις αφέθηκε
            ks->changed_keys[i] = 1;
            ks->active_keys[i] = 0;
			k08midi_synth_note(state_playing_channel(state), i, 0);
        } else{
			ks->changed_keys[i] = -1;
		}
	}

	state_update(state, ks, GetFrameTime());
	interface_draw_frame(state);
}

int main() {
	interface_init();
	state = state_create("./assets/back-to-black.mid");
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