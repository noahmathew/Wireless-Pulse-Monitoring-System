/*
    Author : Noah Mathew
    Date : 11/15/2026

    File : processor.cpp
    Summary : Handling updating thresholds and intervals for incoming samples.
*/
#include "processor.h"

/* Necessary Libraries/Preprocessors */
#include <algorithm>
#include <cmath>
/**********************************************************/

/* Clearing the detector before a new acquisition sequence. */
void PulseProcessor::reset() {
    calibration.clear();
    intervals.clear();
    last_interval.last_sample = 0;
    last_interval.last_beat = 0;
    hasSample = false;
    isLow = false;
}
/**********************************************************/

/* Updating adaptive thresholds and accepting intervals between 300 and 2000 ms. */
std::array<double,4> PulseProcessor::update(const PulseSample& sample) {

    if (!std::isfinite(sample.amplitude)){
         return metrics();
    }
    

    // Restarting calibration after reversed timestamps or a sampling gap exceeding one second.
    if (hasSample && (sample.timestamp_ms <= last_interval.last_sample || sample.timestamp_ms - last_interval.last_sample > 1000)) {
        reset();
    }

    // Updating current sample
    last_interval.last_sample = sample.timestamp_ms;
    hasSample = true;
    calibration.push_back(sample);

    while (calibration.size() > 2048 || sample.timestamp_ms - calibration.front().timestamp_ms > 2000){
        calibration.pop_front();
    }

    while (!intervals.empty() && sample.timestamp_ms - intervals.front().timestamp_ms > 60000){
        intervals.pop_front();
    }

    // Expiring measurements after three seconds without a detected pulse.
    if (last_interval.last_beat != 0 && sample.timestamp_ms - last_interval.last_beat > 3000) {
        last_interval.last_beat = 0;
        intervals.clear();
    }

    if (calibration.size() < 3 || sample.timestamp_ms - calibration.front().timestamp_ms < 500){
        return metrics();
    }

    double low = sample.amplitude; // Tracking the lowest calibration amplitude.
    double high = sample.amplitude; // Tracking the highest calibration amplitude.
    
    // Inspecting each retained calibration sample.
    for (PulseSample& point : calibration) { 
        low = std::min(low, point.amplitude);
        high = std::max(high, point.amplitude);
    }

    double span = high - low; // Measuring the recent signal's dynamic range.

    if (!std::isfinite(span) || span <= 1e-9){
        return metrics();
    }

    if (sample.amplitude <= low + span * 0.35){
        isLow = true;
    } 

    if (isLow && sample.amplitude >= low + span * 0.65) {

        isLow = false;

        if (last_interval.last_beat != 0) {

            const double elapsed = sample.timestamp_ms - last_interval.last_beat; // Measuring the candidate pulse interval.
            
            // Ignoring refractory crossings without moving the last accepted pulse.
            if (elapsed < 300){
                return metrics();
            } 

            if (elapsed <= 2000) {

                intervals.push_back({sample.timestamp_ms, elapsed});
                
                if (intervals.size() > 100){
                    intervals.pop_front();
                } 

            } else {
                // Breaking successive-interval calculations across missing pulses.
                intervals.clear();
            }
        }
        
        last_interval.last_beat = sample.timestamp_ms;
    }


    return metrics(); // Returning the updated bpm, ipm, hrstd, rmssd.
}
/**********************************************************/

/* Calculating rolling rate and variability from accepted consecutive intervals. */
std::array<double,4> PulseProcessor::metrics() const {

    std::array<double,4> result = {-1, -1, -1, -1}; // Accumulating available measurements for the caller.


    double total = 0; // Summing accepted interval durations.
    double rate_mean = 0; // Accumulating the mean instantaneous rate.
    double rate_m2 = 0; // Accumulating squared rate deviations with Welford's method.
    double differences = 0; // Summing squared successive interval differences.
    double previous = 0; // Retaining the preceding interval duration.

    std::size_t count = 0; // Counting processed intervals.
    
    // Handling empty deque
    if (intervals.empty()) {
        return result;
    }

    // Inspecting each accepted interval.
    for (const Interval& interval : intervals) { 

        // Updating total duration and total sample count
        total += interval.duration_ms; 
        count++; 

        const double rate = 60000.0 / interval.duration_ms; // Converting the interval to pulses per minute.
        const double delta = rate - rate_mean; // Measuring the rate's deviation from the running mean.
        
        rate_mean += delta / static_cast<double>(count); 
        rate_m2 += delta * (rate - rate_mean);

        if (count > 1) {
            const double difference = interval.duration_ms - previous; // Measuring adjacent interval variation.
            differences += difference * difference;
        }

        previous = interval.duration_ms; 
        
    }

    result[0] = 60000.0 * static_cast<double>(count) / total;
    result[1] = 60000.0 / intervals.back().duration_ms;

    if (count >= 2) {
        result[2] = std::sqrt(std::max(0.0, rate_m2 / static_cast<double>(count)));
        result[3] = std::sqrt(differences / static_cast<double>(count - 1));
    }

    return result;
}

/* EOF */