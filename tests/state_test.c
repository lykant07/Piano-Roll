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
	
	List ListEvents1 = state_playback_events(state, 10);
	TEST_ASSERT(list_size(ListEvents1) == 0);
	list_destroy(ListEvents1);

	info->time = 8;
	List ListEvents2_1 = state_playback_events(state, 1); // 7 μεχρι 8 secs
	List ListEvents2_2 = list_create(free);

	MidiEvent Note1 = malloc(sizeof(*Note1)); Note1->type = MIDI_NOTE; Note1->time = 7.096; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Note1);
	MidiEvent Note2 = malloc(sizeof(*Note2)); Note2->type = MIDI_NOTE; Note2->time = 7.213; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Note2);
	MidiEvent Program1 = malloc(sizeof(*Program1)); Program1->type = MIDI_PROGRAM_CHANGE; Program1->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Program1);
	MidiEvent Control1 = malloc(sizeof(*Control1)); Control1->type = MIDI_CONTROL_CHANGE; Control1->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Control1);
	MidiEvent Control2 = malloc(sizeof(*Control2)); Control2->type = MIDI_CONTROL_CHANGE; Control2->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Control2);
	MidiEvent Control3 = malloc(sizeof(*Control3)); Control3->type = MIDI_CONTROL_CHANGE; Control3->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Control3);
	MidiEvent Control4 = malloc(sizeof(*Control4)); Control4->type = MIDI_CONTROL_CHANGE; Control4->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Control4);
	MidiEvent Control5 = malloc(sizeof(*Control5)); Control5->type = MIDI_CONTROL_CHANGE; Control5->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Control5);
	MidiEvent Control6 = malloc(sizeof(*Control6)); Control6->type = MIDI_CONTROL_CHANGE; Control6->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Control6);
	MidiEvent Note3 = malloc(sizeof(*Note3)); Note3->type = MIDI_NOTE; Note3->time = 7.741; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Note3);
	MidiEvent Note4 = malloc(sizeof(*Note4)); Note4->type = MIDI_NOTE; Note4->time = 7.858; list_insert_next(ListEvents2_2, list_last(ListEvents2_2), Note4);

	for (ListNode node1 = list_first(ListEvents2_1), node2 = list_first(ListEvents2_2);
		 node1 != LIST_EOF && node2 != LIST_EOF;
		 node1 = list_next(ListEvents2_1, node1), node2 = list_next(ListEvents2_2, node2)){

		MidiEvent event1 = list_node_value(ListEvents2_1, node1);
		MidiEvent event2 = list_node_value(ListEvents2_2, node2);
		
		TEST_ASSERT(event1->type == event2->type && double_equal(event1->time, event2->time));
	}
}


void test_state_update() {
	State state = state_create("test.mid");
	TEST_ASSERT(state != NULL);

	// Παράδειγμα:
	struct key_state ks = empty_key_state();
	ks.space = true;

	state_info(state)->time = 3.870; //Πρώτη νότα πρώτου clip
	ks.active_keys[36] = 100;
	ks.changed_keys[36] = 1;
	state_update(state, &ks, 0);
	TEST_ASSERT(!state_info(state)->paused);
	ks.space = false;

	state_info(state)->time = 3.987; //Τέλος πρώτης νότας πρώτου clip
	ks.active_keys[36] = 0;
	state_update(state, &ks, 0);
	

	ks.changed_keys[36] = -1;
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
