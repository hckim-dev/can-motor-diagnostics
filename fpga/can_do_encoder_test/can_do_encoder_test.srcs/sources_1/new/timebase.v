`timescale 1ns / 1ps

module timebase(
    input  clk,       // Basys3 100 MHz
    input  reset,     // active-high
    output tick,      // 1 µs마다 발생하는 enable
    output reg  [31:0] tick_us
    );

    reg [6:0] div_count;

    assign tick = !reset && (div_count == 7'd99);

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
