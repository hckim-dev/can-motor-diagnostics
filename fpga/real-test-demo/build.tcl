set source_dir [file dirname [file normalize [info script]]]
if {$argc != 1} { error "Specify an output directory" }
set out_dir [file normalize [lindex $argv 0]]
file mkdir $out_dir
read_verilog [list [file join $source_dir real_test_demo.v] \
    [file join $source_dir ../can_do_encoder_test/can_do_encoder_test.srcs/sources_1/new/uart_tx.v]]
read_xdc [file join $source_dir real_test_demo.xdc]
synth_design -top real_test_demo -part xc7a35tcpg236-1
opt_design
place_design
route_design
report_timing_summary -file [file join $out_dir timing.txt]
foreach delay_type {max min} {
    set paths [get_timing_paths -delay_type $delay_type -max_paths 1]
    if {[llength $paths] == 0 || [get_property SLACK $paths] < 0} {
        error "Timing check failed for $delay_type paths"
    }
}
write_bitstream -force [file join $out_dir real_test_demo.bit]
