/*
    Author : Noah Mathew
    Date : 11/15/2026
    File : main.cpp
    Summary : Connecting Bluetooth acquisition, pulse processing, and display updates.
*/

/* Necessary Libraries/Preprocessors */
#include "GUI.h"
#include "processor.h"
#include "server.h"
#include <iostream>
/**********************************************************/


/* Local Variables for main and poll receiver s*/
static Server server; // Owning the Bluetooth receiver.
static GUI gui; // Owning the monitor's display state.
static PulseProcessor processor; // Retaining bounded detection and measurement state.
static gint64 last_received = 0; // Tracking the monotonic arrival time of the latest sample.
static bool receiving = false; // Tracking whether the display currently shows live measurements.
/**********************/

// Polling the receiver through user_data without starving GTK event dispatch.
gboolean poll_receiver(gpointer) {

    PulseSample sample; // Receiving the next validated acquisition sample.
    const gint64 now = g_get_monotonic_time(); // Measuring arrival freshness in microseconds.
    bool updated = false; // Tracking whether this poll receives any valid samples.


    // Clearing measurements and calibration after three seconds without valid arrivals.
    if (receiving && now - last_received > 3000000) {
        processor.reset();
        gui.update_metrics({-1, -1, -1, -1});
        gui.set_status("Waiting for samples; signal interrupted");
        receiving = false;
    }

    // Collecting max of 100 samples from the PulseSensor over bluetooth
    for (int i = 0; i < 100 && server.try_receive(sample); i++) { // Bounding samples processed per GTK tick.
        gui.update_sample(sample);
        processor.update(sample);
        last_received = now;
        updated = true;
    }

    // When the data is updated, we will update the metrics.
    if (updated) {

        gui.update_metrics(processor.metrics());

        if (!receiving){
            gui.set_status("Receiving pulse samples");
        } 

        receiving = true;
    }

    return G_SOURCE_CONTINUE; // keeps polling data until false (close)
}
/**********************/


/* Main */
int main(int argc, char* argv[]) {
    
    // Intializing the GUI
    if (!gui.initialize(argc, argv)) {
        std::cerr << "Could not initialize GTK. Run in a graphical session.\n";
        return 1;
    }

    const bool receiver_started = server.start(); // Recording Bluetooth listener startup success.

    // Setting status based off of when data is collected
    gui.set_status(receiver_started
        ? "Receiver started; waiting for samples"
        : "Receiver unavailable; check Bluetooth adapter and RFCOMM channel 1");

    // Scheduling reception on the GTK main thread every twenty milliseconds.
    const guint timer = receiver_started ? g_timeout_add(20, poll_receiver, nullptr) : 0; // Retaining the polling source identifier.

    gui.run(); // display GUI updates

    // Removing the polling source before releasing receiver resources.
    if (timer != 0) {
        g_source_remove(timer);
    }
    server.stop();

    return 0;
}
/* EOF */