`timescale 1ns/1ps

// Preserve simultaneous event snapshots before the single-write UART FIFO.
module event_scheduler (
    input wire clk,
    input wire reset,
    input wire [4:0] requests,
    input wire [599:0] records,
    output wire event_valid,
    output wire [119:0] event_data,
    input wire event_ready,
    output reg overflow_latched
);
    reg [119:0] queue [0:7];
    reg [2:0] read_ptr, write_ptr;
    reg [3:0] count;
    reg [3:0] requested, accepted;
    wire pop = event_valid && event_ready;
    wire [3:0] free_slots = 4'd8 - count + pop;
    reg [2:0] slot;
    integer i;
    assign event_valid = count != 0;
    assign event_data = queue[read_ptr];

    always @(posedge clk) begin
        if (reset) begin
            read_ptr <= 0;
            write_ptr <= 0;
            count <= 0;
            overflow_latched <= 0;
        end else begin
            requested = 0;
            if (pop) begin
                read_ptr <= read_ptr + 1'b1;
            end
            // Packed low to high: START, INJECT, DIAG, END, ABORT.
            for (i = 0; i < 5; i = i + 1) begin
                if (requests[i]) begin
                    if (requested < free_slots) begin
                        slot = write_ptr + requested[2:0];
                        queue[slot] <= records[i*120 +: 120];
                    end else begin
                        overflow_latched <= 1;
                    end
                    requested = requested + 1'b1;
                end
            end
            accepted = requested < free_slots ? requested : free_slots;
            write_ptr <= write_ptr + accepted[2:0];
            count <= count - pop + accepted;
        end
    end
endmodule
