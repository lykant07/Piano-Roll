//////////////////////////////////////////////////////////////////
//
// Test για το state.h module
//
//////////////////////////////////////////////////////////////////

#include <stdlib.h>
#include <math.h>
#include <memory.h>
#include "acutest.h"			// Απλή βιβλιοθήκη για unit testing

#include "state.h"


///// Βοηθητικές συναρτήσεις ////////////////////////////////////////
//
// σύγκριση double
static bool double_equal(double a, double b) {
	return fabs(a-b) < 1e-6;
}

// αρχικοποίηση πλήκτρων (κανένα πατημένο)
static struct key_state empty_key_state() {
	struct key_state ks = { .space=false, .n=false };
	memset(ks.active_keys, 0, sizeof(ks.active_keys));
	memset(ks.changed_keys, -1, sizeof(ks.changed_keys));
	return ks;
}
/////////////////////////////////////////////////////////////////////


void test_state_create() {
	State state = state_create("test.mid");
	TEST_ASSERT(state != NULL);

	StateInfo info = state_info(state);
	TEST_ASSERT(info != NULL);
	TEST_ASSERT(info->paused);
	TEST_ASSERT(!info->game_over);
	TEST_ASSERT(double_equal(info->time, 0.0));
	TEST_ASSERT(info->level == 1);

	state_destroy(state);
}

void test_state_basic_functions() {
	State state = state_create("test.mid");
	TEST_ASSERT(state != NULL);

	TEST_ASSERT(state_playing_channel(state) == 9);
	TEST_ASSERT(double_equal(state_measure_duration(state), 1.93548));
	TEST_ASSERT(double_equal(state_total_duration(state), 18.987));

	state_destroy(state);
}

void test_state_displayed_notes(){
	State state = state_create("test.mid");

	List ListNotes1 = state_displayed_notes(state, 0);
	TEST_ASSERT(list_size(ListNotes1) == 0);

	//Οι 3 πρώτες νότες
	MidiEvent note1 = malloc(sizeof(*note1)); note1->time = 3.870; note1->channel = 9; list_insert_next(ListNotes1, list_last(ListNotes1), note1);
	MidiEvent note2 = malloc(sizeof(*note2)); note2->time = 3.987; note2->channel = 9; list_insert_next(ListNotes1, list_last(ListNotes1), note2);
	MidiEvent note3 = malloc(sizeof(*note3)); note3->time = 4.354; note3->channel = 9; list_insert_next(ListNotes1, list_last(ListNotes1), note3);

	List ListNotes2 = state_displayed_notes(state, 4.4);

	for (ListNode node1 = list_first(ListNotes1), node2 = list_first(ListNotes2);
		 node1 != LIST_EOF && node2 != LIST_EOF;
		 node1 = list_next(ListNotes1, node1), node2 = list_next(ListNotes2, node2)){

		MidiEvent event1 = list_node_value(ListNotes1, node1);
		MidiEvent event2 = list_node_value(ListNotes2, node2);

		TEST_ASSERT(event1->channel == event2->channel && double_equal(event1->time, event2->time));
	}

	free(note1); free(note2); free(note3); list_destroy(ListNotes1); list_destroy(ListNotes2); state_destroy(state);
}

void test_state_playback_events(){
	State state = state_create("test.mid");
	StateInfo info = state_info(state);
	struct key_state ks = empty_key_state();

	info->paused = false;

	//Παίζουμε μια νότα το χρονικό διάστημα 7-7.5s
	info->time = 7;
	ks.active_keys[0] = 100; //+36 επειδή το min_key στο 1ο clip ειναι 36
	ks.changed_keys[0] = 1;
	state_update(state, &ks, 0);
	
	info->time = 7.5;
	ks.active_keys[0] = 0;
	state_update(state, &ks, 0);
	ks.changed_keys[0] = -1;
	
	info->time = 7.7505; //Πρώτο Clip end
	state_update(state, &ks, 0);

	//Το 1ο κλιπ ξεκινα την στιγμη 3.87s και επαναλαμβάνεται στα 7.741s, άρα περιμένουμε
	//η νότα που παίξαμε να έχει αποθηκευτεί στην χρονική στιγμή 7.741 + (7 - 3.87) = 10.871s.
	info->time = 12;
	state_update(state, &ks, 0);
	List ListEvents2_1 = state_playback_events(state, 2); // 10 μεχρι 12 secs
	List ListEvents2_2 = list_create(free);

	MidiEvent Note1 = malloc(sizeof(*Note1)); Note1->type = MIDI_NOTE; Note1->time = 10.871; Note1->key = 36; Note1->velocity = 100; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Note1);
	MidiEvent Note1_off = malloc(sizeof(*Note1_off)); Note1_off->type = MIDI_NOTE; Note1_off->time = 11.371; Note1_off->key = 36; Note1_off->velocity = 0; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Note1_off);

	for (ListNode node1 = list_first(ListEvents2_1), node2 = list_first(ListEvents2_2);
		 node1 != LIST_EOF && node2 != LIST_EOF;
		 node1 = list_next(ListEvents2_1, node1), node2 = list_next(ListEvents2_2, node2)){
			 
		MidiEvent event1 = list_node_value(ListEvents2_1, node1);
		MidiEvent event2 = list_node_value(ListEvents2_2, node2);
		//printf("\n%d %f %d %d %d\n", event1->type, event1->time, event1->channel, event1->key, event1->velocity);
		//printf("%d %f %d %d %d\n", event2->type, event2->time, event2->channel, event2->key, event2->velocity);
		
		TEST_ASSERT(event1->type == event2->type && double_equal(event1->time, event2->time));

		if (event1->type == MIDI_NOTE){
			TEST_ASSERT((event1->key == event2->key) && (event1->velocity == event2->velocity));
		} else if (event1->type == MIDI_PROGRAM_CHANGE){
			TEST_ASSERT(event1->channel == event2->channel && event1->program == event2->program);
		} else{
			TEST_ASSERT(event1->channel == event2->channel && event1->control == event2->control && event1->control_value == event2->control_value);
		}
	}
	
	list_destroy(ListEvents2_1);
	list_destroy(ListEvents2_2);
	state_destroy(state);

}


void test_state_update() {
	State state = state_create("test.mid");
	TEST_ASSERT(state != NULL);

	// Παράδειγμα:
	struct key_state ks = empty_key_state();
	ks.space = true;

	state_info(state)->time = 3.870; //Πρώτη νότα πρώτου clip
	ks.active_keys[0] = 100; //+36 επειδή το min_key στο 1ο clip ειναι 36
	ks.changed_keys[0] = 1;
	state_update(state, &ks, 0);
	TEST_ASSERT(!state_info(state)->paused);
	ks.space = false;

	state_info(state)->time = 3.987; //Τέλος πρώτης νότας πρώτου clip
	ks.active_keys[0] = 0;
	state_update(state, &ks, 0);
	

	ks.changed_keys[0] = -1;
	state_info(state)->time = 7.7505; //Τέλος του 1ου clip
	state_update(state, &ks, 0);
	TEST_ASSERT(fabs(state_info(state)->accuracy - 0.125) < 0.001);
	TEST_ASSERT(fabs(state_info(state)->score - 1) < 0.001);

	state_destroy(state);
}


// Λίστα με όλα τα tests προς εκτέλεση
TEST_LIST = {
	{ "test_state_create", test_state_create },
	{ "test_state_basic_functions", test_state_basic_functions },
	{ "test_state_displayed_notes", test_state_displayed_notes },
	{ "test_state_playback_events", test_state_playback_events },
	{ "test_state_update", test_state_update },

	{ NULL, NULL } // τερματίζουμε τη λίστα με NULL
};
