`timescale 1ns/1ps

module event_fifo #(
    parameter integer WIDTH = 120,
    parameter integer DEPTH = 16
) (
    input  wire                 clk,
    input  wire                 reset,
    input  wire                 push_valid,
    input  wire [WIDTH-1:0]     push_data,
    output wire                 push_ready,
    output wire                 pop_valid,
    output wire [WIDTH-1:0]     pop_data,
    input  wire                 pop_ready,
    output reg                  overflow_latched
);
    localparam integer PTR_WIDTH = DEPTH > 1 ? $clog2(DEPTH) : 1;
    localparam integer COUNT_WIDTH = $clog2(DEPTH + 1);

    reg [WIDTH-1:0] memory [0:DEPTH-1];
    reg [PTR_WIDTH-1:0] write_ptr;
    reg [PTR_WIDTH-1:0] read_ptr;
    reg [COUNT_WIDTH-1:0] count;

    wire pop = pop_valid && pop_ready;
    wire push = push_valid && push_ready;

    assign pop_valid = count != 0;
    assign pop_data = memory[read_ptr];
    assign push_ready = count != DEPTH || pop;

    always @(posedge clk) begin
        if (reset) begin
            write_ptr <= 0;
            read_ptr <= 0;
            count <= 0;
            overflow_latched <= 1'b0;
        end else begin
            if (push) begin
                memory[write_ptr] <= push_data;
                write_ptr <= (write_ptr == DEPTH-1) ? 0 : write_ptr + 1'b1;
            end

            if (pop)
                read_ptr <= (read_ptr == DEPTH-1) ? 0 : read_ptr + 1'b1;

            case ({push, pop})
                2'b10: count <= count + 1'b1;
                2'b01: count <= count - 1'b1;
                default: count <= count;
            endcase

            if (push_valid && !push_ready)
                overflow_latched <= 1'b1;
        end
    end
endmodule
