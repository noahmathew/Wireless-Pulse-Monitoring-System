/*
    Author : Noah Mathew
    Date : 11/15/2026

    File : GUI.cpp
    Summary : Displaying the received waveform and processed pulse measurements.
    Note: Used AI to implement this portion.
*/

#include "GUI.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

namespace {
// Formatting value with one decimal place or an unavailable marker.
std::string format_metric(const double value) {

    if (value == -1 || !std::isfinite(value)){
        return "--";
    }

    std::ostringstream text; // Building the displayed measurement text.
    text << std::fixed << std::setprecision(1) << value;

    return text.str();
}
}

// Creating the GTK window and its display widgets using argc and argv.
bool GUI::initialize(int& argc, char**& argv) {
    if (window_) return true;
    if (!gtk_init_check(&argc, &argv)) return false;

    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window_), "Wireless Pulse Monitor");
    gtk_window_set_default_size(GTK_WINDOW(window_), 800, 450);
    gtk_container_set_border_width(GTK_CONTAINER(window_), 16);
    g_signal_connect(window_, "destroy", G_CALLBACK(on_destroy), this);

    GtkWidget* layout = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12); // Arranging widgets vertically.
    gtk_container_add(GTK_CONTAINER(window_), layout);

    status_label_ = gtk_label_new("Receiver not started");
    gtk_box_pack_start(GTK_BOX(layout), status_label_, FALSE, FALSE, 0);

    waveform_ = gtk_drawing_area_new();
    gtk_widget_set_size_request(waveform_, 600, 260);
    g_signal_connect(waveform_, "draw", G_CALLBACK(on_draw), this);
    gtk_box_pack_start(GTK_BOX(layout), waveform_, TRUE, TRUE, 0);

    sample_label_ = gtk_label_new("Waiting for pulse samples");
    gtk_box_pack_start(GTK_BOX(layout), sample_label_, FALSE, FALSE, 0);
    metrics_label_ = gtk_label_new(nullptr);
    gtk_box_pack_start(GTK_BOX(layout), metrics_label_, FALSE, FALSE, 0);
    update_metrics({-1,-1,-1,-1});
    gtk_widget_show_all(window_);
    return true;
}

// Dispatching GTK events while the monitor window is open.
void GUI::run() {
    if (window_) gtk_main();
}

// Updating the status label with message.
void GUI::set_status(const char* message) {
    if (status_label_) gtk_label_set_text(GTK_LABEL(status_label_), message);
}

// Retaining sample in the bounded history and requesting a redraw.
void GUI::update_sample(const PulseSample& sample) {
    if (!sample_label_ || !std::isfinite(sample.amplitude)) return;
    std::ostringstream text; // Building the displayed measurement text.
    text << "Sample time: " << sample.timestamp_ms
         << " ms    Amplitude: " << sample.amplitude;
    gtk_label_set_text(GTK_LABEL(sample_label_), text.str().c_str());
    // Clearing the plot when a new acquisition sequence starts.
    if (!samples_.empty() && sample.timestamp_ms <= samples_.back().timestamp_ms) samples_.clear();
    samples_.push_back(sample);
    while (samples_.size() > 4096 || sample.timestamp_ms - samples_.front().timestamp_ms > 10000)
        samples_.pop_front();
    gtk_widget_queue_draw(waveform_);
}

// Formatting the rolling metrics and displaying unavailable values as dashes.
void GUI::update_metrics(const std::array<double,4>& metrics) {

    if (!metrics_label_){
        return;
    }

    // Combining the available metrics into a single display string.
    const std::string text = "BPM: " + format_metric(metrics[0])
        + "    IPM: " + format_metric(metrics[1])
        + "    HRSTD (BPM): " + format_metric(metrics[2])
        + "    RMSSD (ms): " + format_metric(metrics[3]);

    gtk_label_set_text(GTK_LABEL(metrics_label_), text.c_str());
}

// Releasing widget references through user_data and stopping event dispatch.
void GUI::on_destroy(GtkWidget*, gpointer user_data) {
    auto& gui = *static_cast<GUI*>(user_data); // Accessing the owning GUI instance.
    gui.window_ = nullptr;
    gui.waveform_ = nullptr;
    gui.status_label_ = nullptr;
    gui.sample_label_ = nullptr;
    gui.metrics_label_ = nullptr;
    gui.samples_.clear();
    if (gtk_main_level() != 0) gtk_main_quit();
}

// Drawing a ten-second waveform using widget dimensions and the Cairo context cr.
gboolean GUI::on_draw(GtkWidget* widget, cairo_t* cr, gpointer user_data) {
    const auto& gui = *static_cast<GUI*>(user_data); // Accessing the retained waveform samples.
    const double width = gtk_widget_get_allocated_width(widget); // Reading the drawing area's width.
    const double height = gtk_widget_get_allocated_height(widget); // Reading the drawing area's height.
    const double left = 85; // Reserving space for amplitude labels.
    const double top = 35; // Reserving space for the chart title.
    const double plot_width = width - left - 20; // Measuring the usable horizontal span.
    const double plot_height = height - top - 40; // Measuring the usable vertical span.
    cairo_set_source_rgb(cr, 0.10, 0.12, 0.15);
    cairo_paint(cr);
    if (plot_width <= 0 || plot_height <= 0) return FALSE;
    cairo_set_source_rgb(cr, 0.85, 0.88, 0.90);
    cairo_set_font_size(cr, 12);
    cairo_move_to(cr, left, 20);
    cairo_show_text(cr, "Pulse amplitude (transmitter units)");

    // Drawing the grid and relative acquisition-time labels.
    for (int i = 0; i <= 5; ++i) { // Tracking the current two-second grid division.
        const double x = left + plot_width * i / 5.0; // Positioning the current vertical grid line.
        const std::string label = std::to_string(-10 + 2 * i) + " s"; // Labeling time relative to the latest sample.
        cairo_set_source_rgb(cr, 0.25, 0.28, 0.32);
        cairo_move_to(cr, x, top);
        cairo_line_to(cr, x, top + plot_height);
        cairo_stroke(cr);
        cairo_set_source_rgb(cr, 0.85, 0.88, 0.90);
        cairo_move_to(cr, x - 12, height - 15);
        cairo_show_text(cr, label.c_str());
    }
    if (gui.samples_.empty()) {
        cairo_move_to(cr, left + 20, top + 30);
        cairo_show_text(cr, "Waiting for pulse samples");
        return FALSE;
    }
    double low = gui.samples_.front().amplitude; // Tracking the minimum visible amplitude.
    double high = low; // Tracking the maximum visible amplitude.
    for (const auto& sample : gui.samples_) { // Inspecting the visible amplitude range.
        low = std::min(low, sample.amplitude);
        high = std::max(high, sample.amplitude);
    }
    // Scaling before subtraction to avoid overflow with large finite amplitudes.
    const double scale = std::max({1.0, std::abs(low), std::abs(high)}); // Normalizing the visible amplitudes.
    const double minimum = low / scale; // Recording the normalized minimum.
    const double span = high / scale - minimum; // Measuring the normalized amplitude range.
    const std::uint64_t latest = gui.samples_.back().timestamp_ms; // Anchoring the plot to acquisition time.
    for (int i = 0; i <= 2; ++i) { // Tracking the amplitude label division.
        std::ostringstream label; // Formatting the amplitude-axis value.
        label << std::setprecision(4) << (low * (i / 2.0) + high * (1.0 - i / 2.0));
        cairo_move_to(cr, 3, top + plot_height * (0.05 + 0.9 * i / 2.0) + 4);
        cairo_show_text(cr, label.str().c_str());
    }
    cairo_save(cr);
    cairo_rectangle(cr, left, top, plot_width, plot_height);
    cairo_clip(cr);
    cairo_set_source_rgb(cr, 0.25, 0.90, 0.65);
    cairo_set_line_width(cr, 1.5);
    bool first = true; // Tracking the beginning of each continuous waveform segment.
    std::uint64_t previous = 0; // Tracking the preceding sample time for gap detection.
    for (const auto& sample : gui.samples_) { // Plotting each retained sample.
        const double x = left + plot_width * (1.0 - static_cast<double>(latest - sample.timestamp_ms) / 10000.0); // Mapping acquisition time to pixels.
        const double fraction = span > 1e-12 ? (sample.amplitude / scale - minimum) / span : 0.5; // Mapping amplitude into the visible range.
        const double y = top + plot_height * (0.95 - 0.9 * fraction); // Adding vertical padding around the waveform.
        if (first || sample.timestamp_ms - previous > 1000) cairo_move_to(cr, x, y);
        else cairo_line_to(cr, x, y);
        first = false;
        previous = sample.timestamp_ms;
    }
    cairo_stroke(cr);
    cairo_restore(cr);
    return FALSE;
}
