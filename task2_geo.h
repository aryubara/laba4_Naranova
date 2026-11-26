#ifndef TASK2_GEO_H
#define TASK2_GEO_H

#include <cstddef>
#include <vector>

using namespace std;

struct GeoPoint {
    double longitude; // долгота [-180; 180]
    double latitude;  // широта  [-90; 90]
};
//итоговые результаты
struct NearestResult {
    size_t index; 
    GeoPoint point;
    double distKm;//расстояние
};

double calcGeoDistanceKm(const GeoPoint& a, const GeoPoint& b);
NearestResult findNearestSingleThread(const vector<GeoPoint>& points, const GeoPoint& target);
NearestResult findNearestMultiThread(const vector<GeoPoint>& points, const GeoPoint& target, int numThreads);
void runTask2();

#endif
