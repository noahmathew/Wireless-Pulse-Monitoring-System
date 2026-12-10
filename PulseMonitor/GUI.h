/*
    Author : Noah Mathew
    Date : 11/15/2026

    File : GUI.h
    Summary : Displaying the received waveform and processed pulse measurements.
    Note: Used AI to implement this portion.
*/
#ifndef PULSE_MONITOR_GUI_H
#define PULSE_MONITOR_GUI_H

#include <gtk/gtk.h>
#include <deque>
#include <array>
#include "processor.h"
#include "server.h"

class GUI {
public:
    // Initializing GTK using argc and argv and creating the monitor widgets.
    bool initialize(int& argc, char**& argv);
    // Running the GTK event loop.
    void run();
    // Displaying message as the connection status.
    void set_status(const char* message);
    // Buffering sample and refreshing the waveform.
    void update_sample(const PulseSample& sample);    
    // Displaying the available metrics.
    void update_metrics(const std::array<double,4>& metrics);

private:
    // Accessing GTK-owned widgets only from the GTK main thread.
    GtkWidget* window_ = nullptr; // Tracking the top-level monitor window.
    GtkWidget* waveform_ = nullptr; // Tracking the waveform drawing area.
    GtkWidget* status_label_ = nullptr; // Tracking the connection status label.
    GtkWidget* sample_label_ = nullptr; // Tracking the latest sample label.
    GtkWidget* metrics_label_ = nullptr; // Tracking the rolling measurements label.

    std::deque<PulseSample> samples_; // Retaining up to ten seconds or 4096 waveform samples.

    // Clearing widget references and stopping the event loop after destruction.
    static void on_destroy(GtkWidget* widget, gpointer user_data);
    // Drawing the waveform using widget dimensions, cr, and the GUI in user_data.
    static gboolean on_draw(GtkWidget* widget, cairo_t* cr, gpointer user_data);
};

#endif
/* EOF */
