`timescale 1ns/1ps

// Local replay uses the measured 100 MHz timestamps; batch keeps encoder_ab.
module captured_encoder #(
    parameter ROM_FILE = "pwm_profile.mem"
)(
    input wire clk,
    input wire reset,
    input wire [2:0] wave_cmd,
    output reg enc_a,
    output reg enc_b
);
    localparam [2:0] W_IDLE=0, W_START=1, W_HOLD=3, W_RESUME=4;
    localparam [29:0] END_CYCLE=700_000_000;
    (* rom_style = "block" *) reg [31:0] profile [0:32767];
    reg [14:0] index;
    reg [31:0] next_event;
    reg [29:0] elapsed;
    reg finished, resume_seen;
    initial $readmemh(ROM_FILE, profile);

    // Synchronous read allows Vivado to use block RAM instead of LUTs.
    always @(posedge clk) next_event <= profile[index];
    always @(posedge clk) begin
        if (reset || wave_cmd == W_IDLE || wave_cmd == W_START) begin
            index <= 0;
            elapsed <= 0;
            enc_a <= 0;
            enc_b <= 0;
            finished <= 0;
            resume_seen <= 0;
        end else if (wave_cmd == W_HOLD) begin
            resume_seen <= 0;
        end else if (!finished) begin
            if (wave_cmd == W_RESUME && !resume_seen) begin
                {enc_a, enc_b} <= next_event[1:0];
                elapsed <= next_event[31:2];
                index <= index + 1'b1;
                resume_seen <= 1;
            end else if (wave_cmd != W_RESUME) begin
                resume_seen <= 0;
                elapsed <= elapsed + 1'b1;
                if (elapsed + 1'b1 == next_event[31:2]) begin
                    {enc_a, enc_b} <= next_event[1:0];
                    if (next_event[31:2] == END_CYCLE)
                        finished <= 1;
                    else
                        index <= index + 1'b1;
                end
            end
        end
    end
endmodule
