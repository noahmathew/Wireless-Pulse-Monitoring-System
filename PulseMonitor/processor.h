/*
    Author : Noah Mathew
    Date : 11/15/2026

    File : processor.h
    Summary : The processor declaration for handling data metrics.
*/
#ifndef PULSE_MONITOR_PROCESSOR_H
#define PULSE_MONITOR_PROCESSOR_H

#include "server.h"

/* Necessary Libraries/Preprocessors */
#include <deque> // for using double ended queue
#include <array> // for using arrays
#include <cstdint> // for using uint64 data type
/**********************************************************/


/* Class for Detecting pulses over intervals. */
class PulseProcessor {

public:
    // Clearing calibration, pulse history, and measurements.
    void reset();

    // Processing sample and returning measurements from accepted acquisition intervals.
    std::array<double,4> update(const PulseSample& sample);

    // Returning the current rolling measurements.
    std::array<double,4> metrics() const;

private:

    // Contains the interval of each new set of samples of pulse data
    struct Interval {
        std::uint64_t timestamp_ms; // Recording the ending pulse's acquisition time.
        double duration_ms; // Recording the elapsed time between consecutive pulses.
    };

    // Contains the most recent interval of sample pulse data.
    struct LastInterval {
        std::uint64_t last_sample = 0; // Tracking acquisition continuity.
        std::uint64_t last_beat = 0; // Tracking the most recent detected pulse.        
    };

    std::deque<PulseSample> calibration; // Retaining at most two seconds of calibration samples.
    std::deque<Interval> intervals; // Retaining at most sixty seconds or 100 accepted samples.
    LastInterval last_interval; // Retaining the sampled data from the most recently collected data.

    bool hasSample = false; // Tracking if a previous sample exists.
    bool isLow = false; // Tracking a low crossing before the next rising pulse.
};
/**********************************************************/


#endif
/* EOF */
