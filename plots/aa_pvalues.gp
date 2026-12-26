# Usage: gnuplot -e "aa_csv='results/aa_splits.csv'; out_png='results/aa_pvalues.png'" plots/aa_pvalues.gp
if (!exists("aa_csv")) aa_csv = "results/aa_splits.csv"
if (!exists("out_png")) out_png = "results/aa_pvalues.png"

set datafile separator ","
set terminal pngcairo size 900,520 enhanced font "sans,11"
set output out_png

set title "A/A Test: Mann-Whitney p-value per Random Split"
set xlabel "Split Index"
set ylabel "Two-sided p-value"
set yrange [0:1]
set grid
set key top right

plot aa_csv every ::1 using 1:8 with points pt 7 ps 0.5 lc rgb "#1f77b4" title "p-value", \
     0.05 with lines lw 2 dt 2 lc rgb "#d62728" title "alpha = 0.05"
