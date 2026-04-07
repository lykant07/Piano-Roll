#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

#include "ADTList.h"
#include "ADTVector.h"
#include "k08midi.h"
#include "state.h"


// Οι ολοκληρωμένες πληροφορίες της κατάστασης του παιχνιδιού.
// Ο τύπος State είναι pointer σε αυτό το struct, αλλά το ίδιο το struct
// δεν είναι ορατό στον χρήστη.

struct state {
	struct state_info info;  // Γενικές πληροφορίες για την κατάσταση του παιχνιδιού
	MidiFile midi_file;      // Το .mid αρχείο που διαβάσαμε με τη k08midi_file_read
	List midi_events;        // MIDI events προς αναπαραγωγή
	Vector clips;            // Clip προς ηχογράφηση
	uint recording_index;    // index του τρέχοντος (ή επόμενου) clip
	List full_song_track;	// Περιέχει όλες τις νότες που θα εμφανιστούν στον παίκτη
};

// Τμήμα του τραγουδιού στο οποίο υπάρχει marker "rec" και ο χρήστης πρέπει να
// ηχογραφήσει, παίζοντας τις νότες από το αντίστοιχο channel του τραγουδιού. Το
// ηχογραφημένο τμήμα αναπαράγεται σε loop στα σημεία που υπάρχουν οι
// αντίστοιχοι "play" markers.

typedef struct clip {
	String name;		// όνομα
	int channel;		// MIDI κανάλι
	double start;		// χρονικό σημείο έναρξης
	double duration;	// διάρκεια
	List recorded;  	// Ηχογραφημένα MIDI_NOTE events
	List song;			// Περιέχει τις νότες του original song clip
	List plays;     	// Λίστα με τα σημεία αναπαραγωγής του clip (τύπος ClipPlay)
	int min_key;		// Η πιο μικρή τιμή που παίρνει το πεδίο key των MIDI_NOTEs στο clip
}* Clip;

// Τμήμα αναπαραγωγής ενός clip, που προκύπτει από τα "play" markers.

typedef struct clip_play {
	double start;		// χρονικό σημείο έναρξης
	double duration;	// διάρκεια
}* ClipPlay;


// Bοηθητικές συναρτήσεις /////////////////////////////////////////////////////////////////////////////////
//

//Τοποθετεί στην list (ταξινομημένη ως προς τον χρόνο) ένα event.
void add_event_to_list(MidiEvent event, List list){
	for (ListNode node = list_first(list); node != LIST_EOF; node = list_next(list, node)){
		ListNode next_node = list_next(list, node);
		if (next_node == LIST_EOF){
			list_insert_next(list, node, event);
			break;
		}
		MidiEvent nextEvent = list_node_value(list, next_node);
		if (nextEvent->time > event->time){
			list_insert_next(list, node, event);
			break;
		}
	}
}

// Δημιουργεί και επιστρέφει ένα σημείο αναπαραγωγής clip
static ClipPlay create_clip_play(double start, double duration) {
	ClipPlay play = malloc(sizeof(*play));
	play->start = start;
	play->duration = duration;
	return play;
}

// Δημιουργεί και επιστρέφει ένα clip
static Clip create_clip(State state, String name, int channel, double start, double duration) {
	Clip clip = malloc(sizeof(*clip));
	clip->name = strdup(name);
	clip->channel = channel;
	clip->start = start;
	clip->duration = duration;
	clip->recorded = list_create(free);
	clip->song = list_create(free);
	clip->min_key = 128;
	for (ListNode node = list_first(state->midi_file->events); node != LIST_EOF; node = list_next(state->midi_file->events, node)){
		MidiEvent event = list_node_value(state->midi_file->events, node);
		if (event->time > start + duration) break;
		if (event->time < start || event->type != MIDI_NOTE || event->channel != clip->channel) continue;

		MidiEvent copy = malloc(sizeof(*copy));
		*copy = *event;
		list_insert_next(clip->song, list_last(clip->song), copy);
		list_insert_next(state->full_song_track, list_last(state->full_song_track), copy);
		if (event->key < clip->min_key) clip->min_key = event->key;
	}
	clip->plays = list_create(free);
	return clip;
}

// Καταστρέφει ένα clip
static void destroy_clip(Pointer value) {
	Clip clip = value;
	free(clip->name);
	list_destroy(clip->recorded);
	list_destroy(clip->song);
	list_destroy(clip->plays);
	free(clip);
}

// Βρίσκει και επιστρέφει ένα clip με βάση το όνομά του, NULL αν δεν υπάρχει.
static Clip find_clip_by_name(State state, String clip_name) {
	for (int ci = 0; ci < vector_size(state->clips); ci++) {
		Clip clip = vector_get_at(state->clips, ci);
		if (strcmp(clip->name, clip_name) == 0)
			return clip;
	}
	return NULL;
}

// Αντιγράφει στο state->midi_events όλα τα PROGRAM_CHANGE (αλλαγή οργάνου) και
// CONTROL_CHANGE (έλεγχος volume, modulation, sustain, κλπ), ώστε να είναι
// έτοιμα για αναπαραγωγή μαζί με τις ηχογραφημένες νότες. 
static void append_song_control_events(State state) {
	for (ListNode node = list_first(state->midi_file->events); node != LIST_EOF; node = list_next(state->midi_file->events, node)) {
		MidiEvent event = list_node_value(state->midi_file->events, node);
		if (event->type == MIDI_CONTROL_CHANGE || event->type == MIDI_PROGRAM_CHANGE) {
			MidiEvent clone = malloc(sizeof(*clone));
			*clone = *event; // clone
			list_insert_next(state->midi_events, list_last(state->midi_events), clone);
		}
	}
}

// Δημιουργεί clips και clip_plays με βάση τα markers του αρχείου MIDI
static void create_clips(State state) {
	state->clips = vector_create(0, destroy_clip);
	double measure_duration = state_measure_duration(state);

	for (ListNode node = list_first(state->midi_file->events); node != LIST_EOF; node = list_next(state->midi_file->events, node)) {
		MidiEvent event = list_node_value(state->midi_file->events, node);
		if (event->type != MIDI_MARKER)
			continue;

		int channel = 0;
		int measures = 0;
		char clip_name[51]; // στη sscanf διαβάζουμε το πολύ 50 χαρακτήρες για όνομα

		// rec και play markers
		if (sscanf(event->marker, "rec,%50[^,],%d,%d", clip_name, &channel, &measures) == 3) {
			// "rec,<name>,<channel>,<measures>" marker, ορίζει ένα clip προς ηχογράφηση
			Clip clip = create_clip(state, clip_name, channel, event->time, measures * measure_duration);
			vector_insert_last(state->clips, clip);

		} else if (sscanf(event->marker, "play,%50[^,],%d", clip_name, &measures) == 2) {
			// "play,<name>,<measures>" marker, ορίζει ένα σημείο αναπαραγωγής του clip
			Clip clip = find_clip_by_name(state, clip_name);
			assert(clip);	// το .mid αρχείο πρέπει να έχει φτιαχτεί σωστά, για κάθε play να προηγείται ένα rec
			list_insert_next(clip->plays, list_last(clip->plays), create_clip_play(event->time, measures * measure_duration));
		}
	}
}
/////////////////////////////////////////////////////////////////////////////////////////////////////

float get_min_accuracy(State state){
	int lvl = state->info.level;
	return sqrt(1 - pow((lvl-100), 2)/(10000)); //Ο τύπος που δίνει το min accuracy για κάθε lvl.
}

void state_restart(State state, int newLevel){
	k08midi_synth_note_off_all();
	if (newLevel == 1) state->info.paused = true;
	state->info.game_over = false;
	state->info.accuracy = 0.0;
	state->info.score = 0.0;
	state->info.time = 0.0;
	state->info.level = newLevel;
	list_destroy(state->midi_events);
	state->midi_events = list_create(free);
	list_destroy(state->full_song_track);
	vector_destroy(state->clips);
	state->full_song_track = list_create(NULL);
	create_clips(state);
	state->recording_index = 0;
	append_song_control_events(state);
}

State state_create(String midi_file) {
	State state = malloc(sizeof(*state));
	assert(state != NULL);

	state->info.paused = true;
	state->info.game_over = false;
	state->info.accuracy = 0.0;
	state->info.score = 0.0;
	state->info.time = 0.0;
	state->info.level = 1;

	state->midi_file = NULL;
	state->midi_events = list_create(free);

	state->midi_file = k08midi_file_read(midi_file);
	assert(state->midi_file != NULL);

	state->full_song_track = list_create(NULL);
	create_clips(state);
	assert(vector_size(state->clips) > 0);
	state->recording_index = 0;

	list_destroy(state->midi_events);
	state->midi_events = list_create(free);
	append_song_control_events(state);

	return state;
}

StateInfo state_info(State state) {
	return &(state->info);
}

int state_playing_channel(State state) {
	
	// Το state->recording_index ξεκινάει από το 0 και δείχνει πάντα είτε στο
	// clip που ηχογραφείται τώρα, είτε (αν δεν υπάρχει ενεργή ηχογράφηση) στο
	// αμέσως επόμενο clip. Αφού ολοκληρωθούν όλες οι ηχογραφήσεις το
	// recording_index συνεχίζει να δείχνει το τελευταίο clip.
	//
	// Το κανάλι στο οποίο παίζει "live" ο χρήστης είναι το κανάλι του clip στο
	// οποίο δείχνει το recording_index.

	Clip clip = vector_get_at(state->clips, state->recording_index);
	return clip->channel;
}

double state_measure_duration(State state) {
	MidiFile midi = state->midi_file;
	return midi->time_signature[0] * (60.0 / midi->tempo) * (4.0 / midi->time_signature[1]);
}

double state_total_duration(State state) {
	MidiFile midi = state->midi_file;
	return midi->duration;
}

List state_displayed_notes(State state, double time_window) {
	double max_time = state->info.time + time_window;

	List list = list_create(NULL); // Η λίστα την οποία θα επιστρέψουμε (δεν περναμε συναρτηση destroy
	//επειδή τα στοιχεία της λίστας θα αποδεσμευτούν από την k08midi_file_destroy αργότερα

	// Προσπέλαση των events στο τρέχων clip (ή και τα επόμενα εφόσον χρειάζεται)
	//και αποθήκευσή όσων είναι μεταξύ του χρονικού ορίου
	
	for (ListNode node = list_first(state->full_song_track); node != LIST_EOF; node = list_next(state->full_song_track, node)){
		MidiEvent event = list_node_value(state->full_song_track, node);
		if (event->time < state->info.time) continue;
		if (event->time > max_time) break;
		list_insert_next(list, list_last(list), event);
	}

	return list;
}

List state_playback_events(State state, double since) {
	double min_time = state->info.time - since;
	if (min_time < 0) min_time = 0;

	List list = list_create(NULL); // Η λίστα την οποία θα επιστρέψουμε (δεν περναμε συναρτηση destroy
	//επειδή τα στοιχεία της λίστας θα αποδεσμευτούν από την state_destroy αργότερα

	// Προσπέλαση των events sto state->midi_events και αποθήκευσή όσων είναι MIDI_NOTES,
	//MIDI_CONTROL_CHANGE ή MIDI_PROGRAM_CHANGE μεταξύ του χρονικού ορίου
	// στην λίστα μας, μέχρις ότου να ξεπεραστεί ο τρέχων χρόνος του state.

	List EventsList = state->midi_events;
	for (ListNode node = list_first(EventsList);
		node != LIST_EOF;
		node = list_next(EventsList, node)){
			
		MidiEvent event = list_node_value(EventsList, node);
		if (event->time > state->info.time) break;
		//printf("type=%d t=%f ch=%d key=%d velocity=%d\n", event->type, event->time, event->channel, event->key, event->velocity);
		if (event->time < min_time || event->type == MIDI_MARKER || event->type == MIDI_LYRIC) continue;
		list_insert_next(list, list_last(list), event);
	}

	return list;
}

void state_update(State state, KeyState ks, double elapsed_time) {
	if ((state->info.paused || state->info.game_over) && ks->space){
		//printf("GAME UNPAUSED\n");
		state->info.paused = false; state->info.game_over = false;
	} else if (!state->info.paused && ks->space){
		//printf("GAME PAUSED\n");
		state->info.paused = true;
	}


	if ((state->info.paused && !ks->n) || state->info.game_over){
		if (IsKeyPressed(KEY_BACKSPACE)) state_restart(state, 1);
		return; //Δεν αλλάζει κάτι στο game state
	}

	if (state->info.paused && ks->n) printf("FRAME STEP\n");

	state->info.time += elapsed_time;
	//printf("t=%f\n", state->info.time);
	Clip RecordingClip = vector_get_at(state->clips, state->recording_index); //Το ηχογραφημένο clip
	if (state->info.time > RecordingClip->duration + RecordingClip->start){ //Το clip τελείωσε
		//printf("Clip end t=%f\n", state->info.time);
		for (int i = 0; i < 128; i++){
			if (ks->active_keys[i] > 0){ //Σίγαση των νοτών που παίζουν ακόμη
				MidiEvent NoteOff = malloc(sizeof(*NoteOff));
				NoteOff->type = MIDI_NOTE;
				NoteOff->key = i;
				NoteOff->velocity = 0;
				NoteOff->channel = RecordingClip->channel;
				NoteOff->time = RecordingClip->duration; // Στο τέλος του clip
				//printf("[MIDI NOTE] t=%.3f ch=%d key=%d velocity=%d\n", state->info.time, NoteOff->channel, NoteOff->key, NoteOff->velocity);
				list_insert_next(RecordingClip->recorded, list_last(RecordingClip->recorded), NoteOff);
			}
		}

		//Αντιγραφή του clip στα σημεία του τραγουδιού που καθορίζει το RecordingClip->plays
		for (ListNode PlaysNode = list_first(RecordingClip->plays); PlaysNode != LIST_EOF; PlaysNode = list_next(RecordingClip->plays, PlaysNode)){
			ClipPlay cp = list_node_value(RecordingClip->plays, PlaysNode);
			int replays = 0;

			//Ελέγχουμε εάν χωράει άλλη μια επανάληψη του clip στο ClipPlay
			while ((replays + 1) * RecordingClip->duration < cp->duration + 0.001){ // Επειδή δουλεύουμε με double βάζουμε μια μικρή ανοχή
				for (ListNode NotesNode = list_first(RecordingClip->recorded); NotesNode != LIST_EOF; NotesNode = list_next(RecordingClip->recorded, NotesNode)){
					MidiEvent SavedNote = list_node_value(RecordingClip->recorded, NotesNode); //Αντιγραφή των νοτών του RecordingClip στο state->midi_events
					MidiEvent NewNote = malloc(sizeof(*NewNote));
					NewNote->type = MIDI_NOTE;
					NewNote->key = SavedNote->key;
					NewNote->velocity = SavedNote->velocity;
					NewNote->channel = SavedNote->channel;
					NewNote->time = cp->start + replays * RecordingClip->duration + SavedNote->time; //Ο πραγματικός χρόνος σε σχέση με την αρχή του τραγουδιού
					add_event_to_list(NewNote, state->midi_events);
				}
				replays++;
			}
			/*
			printf("Recording duration: %f\n", RecordingClip->duration);
			printf("Clip start - end: %fs - %fs\n", cp->start, cp->start + cp->duration);
			printf("The clip fits %d time(s) inside of the ClipPlay\n", replays);
			*/
		}
		
		//Εύρεση του accuracy μεταξύ του ηχογραφημένου clip και του original clip
		double clip_accuracy = 0;
		double clip_score = 0;
		List SongEvents = state->midi_file->events;
		List SongClip = list_create(free); //Το original song clip
		int song_note_on_count = 0;
		for (ListNode n = list_first(SongEvents); n != LIST_EOF; n = list_next(SongEvents, n)){
			MidiEvent event = list_node_value(SongEvents, n);
			if (event->time < RecordingClip->start || event->type != MIDI_NOTE) continue;
			if (event->time > RecordingClip->start + RecordingClip->duration) break;

			MidiEvent copy = malloc(sizeof(*copy));
			*copy = *event;

			list_insert_next(SongClip, list_last(SongClip), copy);
			if (event->velocity != 0){
				song_note_on_count++;
			}
		}

		int played_note_on_count = 0;
		for (ListNode n = list_first(RecordingClip->recorded); n != LIST_EOF; n = list_next(RecordingClip->recorded, n)){
			MidiEvent event = list_node_value(RecordingClip->recorded, n);
			if (event->type == MIDI_NOTE && event->velocity != 0) played_note_on_count++;
		}

		//Προσπελάζουμε τα notes του original clip και για κάθε ένα από αυτά βρίσκουμε το match τους
		for (ListNode songNode = list_first(SongClip); songNode != LIST_EOF; songNode = list_next(SongClip, songNode)){
			double note_accuracy = 0;
			MidiEvent songNote = list_node_value(SongClip, songNode);
			
			if (songNote->velocity == 0) continue;
			
			//printf("Searching match for [MIDI NOTE] t=%.3f ch=%d key=%d velocity=%d\n", songNote->time, songNote->channel, songNote->key, songNote->velocity);

			MidiEvent matchingNote = NULL;
			MidiEvent matchingNoteOff = NULL;
			//Εύρεση του matchingNote
			for (ListNode recNode = list_first(RecordingClip->recorded); recNode != LIST_EOF && !matchingNote; recNode = list_next(RecordingClip->recorded, recNode)){
				MidiEvent recNote = list_node_value(RecordingClip->recorded, recNode);
				if (recNote->time + RecordingClip->start > songNote->time + 0.1) break;
				//printf("recNote [MIDI NOTE] t=%.3f ch=%d key=%d velocity=%d\n", recNote->time, recNote->channel, recNote->key, recNote->velocity);
				if (fabs(recNote->time + RecordingClip->start - songNote->time) < 0.1 && recNote->key == songNote->key && recNote->channel == songNote->channel){
					matchingNote = recNote;
					//Εύρεση του matchingNoteOff
					for (ListNode nodeSearch = list_next(RecordingClip->recorded, recNode); nodeSearch != LIST_EOF && !matchingNoteOff; nodeSearch = list_next(RecordingClip->recorded, nodeSearch)){
						MidiEvent noteSearch = list_node_value(RecordingClip->recorded, nodeSearch);
						if (noteSearch->key == matchingNote->key && noteSearch->channel == matchingNote->channel && noteSearch->velocity == 0){
							matchingNoteOff = noteSearch;
						}
					}
				}
			}

			if (matchingNote && matchingNoteOff){
				//printf("Note found [MIDI NOTE] t=%.3f ch=%d key=%d velocity=%d\n", matchingNote->time, matchingNote->channel, matchingNote->key, matchingNote->velocity);
				MidiEvent songNoteOff = NULL;
				//Εύρεση του songNoteOff
				for (ListNode searchNode = list_next(SongClip, songNode); searchNode != LIST_EOF && !songNoteOff; searchNode = list_next(SongClip, searchNode)){
					MidiEvent noteSearch = list_node_value(SongClip, searchNode);
					if (noteSearch->key == songNote->key && noteSearch->channel == songNote->channel && noteSearch->velocity == 0){
						songNoteOff = noteSearch;
						//printf("Found NoteOff\n");
					}
				}
				if (!songNoteOff) continue; //Δεν βρέθηκε κλείσιμο νότας, προσπέρνα την επειδή είναι ελλατωματική (όχι ότι θα συμβεί, αλλά ποτέ δεν ξέρεις..)

				//Εχουμε όλα τα απαραίτητα notes, υπολογισμός accuracy
				double songNoteDuration = songNoteOff->time - songNote->time;
				double recNoteDuration = matchingNoteOff->time - matchingNote->time;
				double time_diff = fabs(songNote->time - (matchingNote->time + RecordingClip->start));
				double duration_diff = fabs(songNoteDuration - recNoteDuration);
				double diff = time_diff + duration_diff;
				if (songNote->channel == 9) diff = time_diff; //Αγνοούμε το duration_diff στα drums
				double score = exp(-pow(diff/0.1, 2));
				note_accuracy = song_note_on_count > played_note_on_count ? score / song_note_on_count : score / played_note_on_count;
				matchingNote->time = songNote->time - RecordingClip->start; //Διόρθωση της μικρής διαφοράς χρόνου
				matchingNoteOff->time = songNoteOff->time - RecordingClip->start;

				clip_score += score;
				clip_accuracy += note_accuracy;
				
				//Διαγραφή του songNote και songNoteOff
				//Θέτουμε το time ίσο με -1 ώστε να μην κάνει match με καμία άλλη recorded νότα.

				songNote->time = -1;
				songNoteOff->time = -1;

			}
			//printf("Note Accuracy: %.2f%%\n", note_accuracy * 100);
		}

		//Εάν το κομμάτι παιχτεί τέλεια, το clip_accuracy είναι 1.
		//ΕΥΡΕΣΗ ΤΟΥ ΝΕΟΥ ACCURACY
		//Εστω:
		//S το άθροισμα των accuracy των προηγούμενων clips.
		//n ο αριθμός των clip που εχουν παιχτεί μέχρι τώρα (με εξαίρεση το τωρινό) (recording_index)
		//y το μεσο accuracy όλων των προηγούμενων clip μαζί (state->info.accuracy)
		//k το accuracy του τωρινού clip (clip_accuracy)
		//Τοτε προφανώς S/n = y -> S = n*y
		//Αρα το νέο μέσο accuracy θα είναι (n*y + k) / (n+1).
		int played_clips = state->recording_index + 1;

		state->info.accuracy = ((played_clips-1)*state->info.accuracy + clip_accuracy) / played_clips;
		state->info.score += clip_score;

		//printf("Clip Accuracy: %.2f%%\n", clip_accuracy * 100);
		//printf("Total accuracy: %.2f%%\n", state->info.accuracy * 100);
		list_destroy(SongClip);

		if (vector_size(state->clips) != state->recording_index + 1){
			state->recording_index++;
		} else{
			if (state->info.accuracy < get_min_accuracy(state)){
				state->info.game_over = true;
				//printf("GAME OVER\n");
			} else{
				//printf("NEXT LEVEL\n");
				state_restart(state, state->info.level + 1);
			}
		}
	} else if (state->info.time >= RecordingClip->start){ //Ηχογράφηση του clip
		for (int i = 0; i < 128; i++){
			if (ks->changed_keys[i] >= 0){ //Το key άλλαξε, αποθήκευσέ το
				MidiEvent NewNote = malloc(sizeof(*NewNote));
				NewNote->type = MIDI_NOTE;
				NewNote->key = i;
				NewNote->velocity = ks->active_keys[i];
				NewNote->channel = RecordingClip->channel;
				NewNote->time = state->info.time - RecordingClip->start;
				//printf("Saved [MIDI NOTE] t=%.3f ch=%d key=%d velocity=%d to recorded.\n", state->info.time, NewNote->channel, NewNote->key, NewNote->velocity);
				list_insert_next(RecordingClip->recorded, list_last(RecordingClip->recorded), NewNote);
			}
		}
	}
}

void state_destroy(State state) {
	//Απελευθέρωση του state->midi_events
	if (state->midi_events) list_destroy(state->midi_events);

	//Απελευθέρωση του state->midi_file
	if (state->midi_file) k08midi_file_destroy(state->midi_file);

	//Απελευθέρωση του state->clips
	if (state->clips) vector_destroy(state->clips);
	
	//Απελευθέρωση του state
	if (state) free(state);
}

int min_clip_key(State state, int index){
	Clip RecordingClip = vector_get_at(state->clips, index);
	return RecordingClip->min_key;
}

int state_recording_index(State state){
	return state->recording_index;
}

