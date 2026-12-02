`timescale 1ns / 1ps

module timebase #(
    parameter integer CLOCK_HZ = 100_000_000
)(
    input  clk,       // Basys3 100 MHz
    input  reset,     // active-high
    output tick,      // 1 µs마다 발생하는 enable
    output reg  [31:0] tick_us
    );

    localparam integer CLOCKS_PER_US = CLOCK_HZ / 1_000_000;
    localparam integer WIDTH = CLOCKS_PER_US > 1 ? $clog2(CLOCKS_PER_US) : 1;
    reg [WIDTH-1:0] div_count;

    assign tick = !reset && (div_count == CLOCKS_PER_US - 1);

    always @(posedge clk) begin
        if (reset) begin
            div_count <= 7'd0;
            tick_us <= 32'd0;
        end else if (tick) begin
            div_count <= 7'd0;
            tick_us <= tick_us + 32'd1;
        end else begin
            div_count <= div_count + 7'd1;
        end
    end
endmodule
