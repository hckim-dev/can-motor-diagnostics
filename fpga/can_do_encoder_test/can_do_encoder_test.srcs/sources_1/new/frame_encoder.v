`timescale 1ns/1ps

module frame_encoder #(
    parameter [15:0] INITIAL_TX_SEQ = 16'd0
) (
    input  wire          clk,
    input  wire          reset,
    input  wire          event_valid,
    input  wire [119:0]  event_data,
    output wire          event_ready,
    output wire          byte_valid,
    output reg  [7:0]    byte_data,
    input  wire          byte_ready,
    output reg  [15:0]   tx_seq
);
    reg [119:0] saved_event;
    reg [15:0] saved_tx_seq;
    reg [15:0] crc;
    reg [4:0] byte_index;
    reg busy;

    wire [7:0] event_kind = saved_event[119:112];
    wire [15:0] run_seq = saved_event[111:96];
    wire [7:0] scenario = saved_event[95:88];
    wire [7:0] phase = saved_event[87:80];
    wire [31:0] tick_us = saved_event[79:48];
    wire [31:0] value = saved_event[47:16];
    wire [15:0] flags = saved_event[15:0];

    assign event_ready = !busy;
    assign byte_valid = busy;

    function automatic [15:0] crc16_next;
        input [15:0] old_crc;
        input [7:0] data;
        integer bit_index;
        reg [15:0] work;
        begin
            work = old_crc ^ {data, 8'h00};
            for (bit_index = 0; bit_index < 8; bit_index = bit_index + 1)
                work = work[15] ? (work << 1) ^ 16'h1021 : work << 1;
            crc16_next = work;
        end
    endfunction

    always @(*) begin
        case (byte_index)
            5'd0:  byte_data = 8'hA5;
            5'd1:  byte_data = 8'h5A;
            5'd2:  byte_data = 8'h01;
            5'd3:  byte_data = event_kind;
            5'd4:  byte_data = saved_tx_seq[7:0];
            5'd5:  byte_data = saved_tx_seq[15:8];
            5'd6:  byte_data = run_seq[7:0];
            5'd7:  byte_data = run_seq[15:8];
            5'd8:  byte_data = scenario;
            5'd9:  byte_data = phase;
            5'd10: byte_data = tick_us[7:0];
            5'd11: byte_data = tick_us[15:8];
            5'd12: byte_data = tick_us[23:16];
            5'd13: byte_data = tick_us[31:24];
            5'd14: byte_data = value[7:0];
            5'd15: byte_data = value[15:8];
            5'd16: byte_data = value[23:16];
            5'd17: byte_data = value[31:24];
            5'd18: byte_data = flags[7:0];
            5'd19: byte_data = flags[15:8];
            5'd20: byte_data = crc[7:0];
            5'd21: byte_data = crc[15:8];
            default: byte_data = 8'h00;
        endcase
    end

    always @(posedge clk) begin
        if (reset) begin
            saved_event <= 0;
            saved_tx_seq <= 0;
            crc <= 16'hFFFF;
            byte_index <= 0;
            busy <= 1'b0;
            tx_seq <= INITIAL_TX_SEQ;
        end else if (!busy) begin
            if (event_valid) begin
                saved_event <= event_data;
                saved_tx_seq <= tx_seq;
                crc <= 16'hFFFF;
                byte_index <= 0;
                busy <= 1'b1;
            end
        end else if (byte_ready) begin
            if (byte_index >= 2 && byte_index <= 19)
                crc <= crc16_next(crc, byte_data);

            if (byte_index == 21) begin
                busy <= 1'b0;
                tx_seq <= tx_seq + 1'b1;
            end else begin
                byte_index <= byte_index + 1'b1;
            end
        end
    end
endmodule
