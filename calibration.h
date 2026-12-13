// SpeechOcean762 training split. Rows are pooled, under 18, and 18+.
// Columns are quality bin centers 0.0 through 1.0 in steps of 0.1.
static const double calibration[3][11] = {
    {0.00, 10.00, 25.00, 45.26, 49.54, 66.31, 79.68, 85.76, 88.31, 90.00, 100.00},
    {0.00, 10.00, 25.00, 48.42, 57.40, 75.16, 80.95, 85.74, 87.70, 90.00, 100.00},
    {0.00, 10.00, 25.47, 44.42, 46.87, 58.75, 78.31, 85.95, 89.28, 90.00, 100.00},
};
