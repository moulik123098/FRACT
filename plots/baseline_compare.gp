# Usage: gnuplot -e "csv_a='results/a/timeseries.csv'; csv_b='results/b/timeseries.csv'; out_png='results/edges_over_time.png'" plots/baseline_compare.gp
if (!exists("csv_a")) csv_a = "results/parser_bug1_aflpp/timeseries.csv"
if (!exists("csv_b")) csv_b = "results/parser_bug1_libfuzzer/timeseries.csv"
if (!exists("out_png")) out_png = "results/edges_over_time.png"

set datafile separator ","
set terminal pngcairo size 900,520 enhanced font "sans,11"
set output out_png

set title "Coverage Over Time (Within-Fuzzer Trajectory)"
set xlabel "Time (s)"
set ylabel "Edges / Coverage Units"
set grid
set key top left

plot csv_a every ::1 using 4:5 with points pt 7 ps 0.8 lc rgb "#d62728" title "Run A", \
     csv_b every ::1 using 4:5 with points pt 5 ps 0.8 lc rgb "#1f77b4" title "Run B"
