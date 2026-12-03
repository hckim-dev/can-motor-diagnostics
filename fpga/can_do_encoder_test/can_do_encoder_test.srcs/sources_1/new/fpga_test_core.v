`timescale 1ns / 1ps

// Protocol-independent FPGA test engine. The UART command parser is intentionally
// outside this module; its future START/STOP pulses connect to batch_start/stop.
module fpga_test_core #(
    parameter integer CLK_HZ = 100_000_000,
    parameter integer BAUD = 115200,
    parameter integer US_BASELINE = 1_000_000,
    parameter integer US_NO_EDGE_END = 2_000_000,
    parameter integer US_GAP_END = 2_000_000,
    parameter integer US_NORMAL_END = 3_000_000,
    parameter integer US_GAP = 500_000,
    parameter integer QUAD_STEP_US = 12_500
)(
    input wire clk,
    input wire reset,
    input wire batch_start,
    input wire batch_stop,
    input wire test_ready,
    input wire diag_fault,
    output reg enc_a,
    output reg enc_b,
    output reg uart_tx,
    output reg [3:0] an,
    output reg [7:0] seg,
    output reg [7:0] scenario,
    output reg [7:0] phase,
    output reg [15:0] run_seq,
    output reg invalid
);
    localparam [7:0] SC_NORMAL=1, SC_NO_EDGE=2, SC_GAP_500=3;
    localparam [7:0] EV_STATUS=1, EV_BASELINE=2, EV_INJECT=3,
                     EV_DIAG=4, EV_END=5, EV_ABORT=6;
    localparam [2:0] IDLE=0, WAIT_READY=1, BASELINE=2, OBSERVE=3,
                     WAIT_NEXT=4, ABORTED=5;

    reg [2:0] state;
    reg [31:0] us_div;
    reg [31:0] now_us;
    reg [31:0] phase_start_us;
    reg [31:0] gap_start_us;
    reg [31:0] t0_us;
    reg [31:0] latency_us;
    reg timing_valid;
    reg diag_seen;
    reg injected;
    reg ready_d, diag_d;
    reg [1:0] ready_sync, diag_sync;
    reg ready_low_seen, diag_low_seen;
    wire ready = ready_sync[1];
    wire diag = diag_sync[1];
    wire ready_rise = ready && !ready_d && ready_low_seen;
    wire ready_fall = !ready && ready_d;
    wire diag_rise = diag && !diag_d && diag_low_seen;
    wire tick_1us = (us_div == (CLK_HZ/1_000_000)-1);

    reg [2:0] wave_state;
    reg [31:0] wave_us;
    reg wave_enabled;
    reg [7:0] event_type;
    reg event_pending;
    reg tx_busy;
    reg [31:0] event_time, event_value;
    reg [15:0] tx_seq;
    reg [7:0] frame [0:21];
    reg [5:0] tx_index;
    reg [15:0] crc;
    reg [15:0] crc_work;
    reg [7:0] crc_byte;
    integer i,j;
    reg [31:0] end_us;

    // 1 MHz shared timebase.
    always @(posedge clk) begin
        if (reset) begin us_div <= 0; now_us <= 0; end
        else if (us_div == (CLK_HZ/1_000_000)-1) begin
            us_div <= 0; now_us <= now_us + 1'b1;
        end else us_div <= us_div + 1'b1;
    end

    always @(posedge clk) begin
        if (reset) begin
            ready_sync <= 0; diag_sync <= 0; ready_d <= 0; diag_d <= 0;
            ready_low_seen <= 0; diag_low_seen <= 0;
        end else begin
            ready_sync <= {ready_sync[0],test_ready};
            diag_sync <= {diag_sync[0],diag_fault};
            ready_d <= ready; diag_d <= diag;
            if (!ready) ready_low_seen <= 1;
            if (!diag) diag_low_seen <= 1;
        end
    end

    // Four-phase quadrature, 20 cycles/s (12.5 ms per transition).
    always @(posedge clk) begin
        if (reset) begin wave_state<=0; wave_us<=0; enc_a<=0; enc_b<=0; end
        else if (!wave_enabled) begin wave_state<=0; wave_us<=0; enc_a<=0; enc_b<=0; end
        else if (tick_1us && ((scenario == SC_NO_EDGE && injected) ||
                 (scenario == SC_GAP_500 && injected && now_us < gap_start_us+US_GAP))) begin
            wave_us <= 0;
        end else if (tick_1us && wave_us >= QUAD_STEP_US-1) begin
            wave_us <= 0;
            case (wave_state)
                0: begin wave_state<=1; enc_a<=0; enc_b<=1; end
                1: begin wave_state<=2; enc_a<=1; enc_b<=1; end
                2: begin wave_state<=3; enc_a<=1; enc_b<=0; end
                default: begin wave_state<=0; enc_a<=0; enc_b<=0; end
            endcase
        end else if (tick_1us) wave_us <= wave_us + 1'b1;
    end

    // Batch FSM; one scenario per fresh READY rising edge, ordered NORMAL,
    // NO_EDGE, GAP_500. Host owns STOP/RESET/ARM between runs.
    always @(posedge clk) begin
        if (reset) begin
            state<=IDLE; scenario<=0; phase<=0; run_seq<=0; invalid<=0;
            phase_start_us<=0; gap_start_us<=0; t0_us<=0; latency_us<=0;
            timing_valid<=0; diag_seen<=0; wave_enabled<=0;
            injected<=0;
            event_pending<=0; event_type<=0; event_time<=0; event_value<=0;
        end else begin
            if (event_pending && !tx_busy) event_pending<=0;
            if (batch_stop && state!=IDLE) begin
                state<=ABORTED; phase<=3; wave_enabled<=0;
                event_pending<=1; event_type<=EV_ABORT; event_time<=now_us; event_value<=0;
            end else case (state)
                IDLE: if (batch_start && ready && !diag && !invalid) begin
                    scenario<=SC_NORMAL; state<=BASELINE; phase<=1;
                    run_seq<=run_seq+1'b1; phase_start_us<=now_us;
                    wave_enabled<=1; timing_valid<=0; diag_seen<=0; injected<=0;
                    event_pending<=1; event_type<=EV_BASELINE; event_time<=now_us; event_value<=0;
                end
                BASELINE: begin
                    if (ready_fall) begin state<=WAIT_READY; wave_enabled<=0; phase<=0; end
                    else if (now_us-phase_start_us>=US_BASELINE) begin
                        state<=OBSERVE; phase<=2; t0_us<=now_us; injected<=0;
                    end
                end
                OBSERVE: begin
                    if (scenario==SC_NORMAL) end_us=US_NORMAL_END;
                    else end_us=(scenario==SC_NO_EDGE)?US_NO_EDGE_END:US_GAP_END;
                    if (scenario!=SC_NORMAL && !injected && now_us-phase_start_us>=US_BASELINE) begin
                        injected<=1; t0_us<=now_us;
                        if (scenario==SC_GAP_500) gap_start_us<=now_us;
                        event_pending<=1; event_type<=EV_INJECT; event_time<=now_us; event_value<=0;
                    end
                    if (!diag_seen && diag_rise && now_us>=t0_us) begin
                        diag_seen<=1; timing_valid<=1; latency_us<=now_us-t0_us;
                        event_pending<=1; event_type<=EV_DIAG; event_time<=now_us; event_value<=now_us-t0_us;
                    end
                    if (scenario!=SC_NORMAL && injected && !diag_seen && now_us-t0_us>=300_000) invalid<=1;
                    if (now_us-phase_start_us>=end_us) begin
                        phase<=3; event_pending<=1; event_type<=EV_END;
                        event_time<=now_us; event_value<=timing_valid?latency_us:0;
                        state<=WAIT_READY; wave_enabled<= (scenario==SC_NORMAL);
                    end
                end
                WAIT_READY: if (!ready) begin
                    if (scenario==SC_NORMAL) scenario<=SC_NO_EDGE;
                    else if (scenario==SC_NO_EDGE) scenario<=SC_GAP_500;
                    else begin state<=IDLE; scenario<=0; phase<=0; end
                    if (scenario!=SC_GAP_500) state<=WAIT_NEXT;
                end
                WAIT_NEXT: if (ready_rise && !diag && !invalid) begin
                    state<=BASELINE; phase<=1; run_seq<=run_seq+1'b1;
                    phase_start_us<=now_us; wave_enabled<=1; timing_valid<=0; diag_seen<=0; injected<=0;
                    event_pending<=1; event_type<=EV_BASELINE; event_time<=now_us; event_value<=0;
                end
                ABORTED: if (!ready) begin state<=IDLE; scenario<=0; phase<=0; end
                default: begin state<=IDLE; invalid<=1; wave_enabled<=0; end
            endcase
        end
    end

    // UART event frames: 22-byte protocol 1.0, CRC-16/CCITT-FALSE.
    reg [15:0] baud_count;
    reg [3:0] bit_index;
    reg [7:0] tx_byte;
    reg [9:0] shift_reg;
    reg [15:0] frame_crc;
    reg [7:0] b;
    integer k;
    always @(posedge clk) begin
        if (reset) begin
            uart_tx<=1; tx_busy<=0; baud_count<=0; bit_index<=0;
            tx_index<=0; tx_seq<=0; frame_crc<=16'hffff; shift_reg<=10'h3ff;
            for (i=0;i<22;i=i+1) frame[i]<=0;
        end else begin
            if (!tx_busy && event_pending) begin
                frame[0]<=8'ha5; frame[1]<=8'h5a; frame[2]<=1; frame[3]<=event_type;
                frame[4]<=tx_seq[7:0]; frame[5]<=tx_seq[15:8];
                frame[6]<=run_seq[7:0]; frame[7]<=run_seq[15:8];
                frame[8]<=scenario; frame[9]<=phase;
                frame[10]<=event_time[7:0]; frame[11]<=event_time[15:8];
                frame[12]<=event_time[23:16]; frame[13]<=event_time[31:24];
                frame[14]<=event_value[7:0]; frame[15]<=event_value[15:8];
                frame[16]<=event_value[23:16]; frame[17]<=event_value[31:24];
                frame[18]<= {5'b0,invalid,diag,ready}; frame[19]<=0;
                frame_crc<=16'hffff;
                for (k=2;k<20;k=k+1) begin
                    b=(k==3)?event_type:(k==4)?tx_seq[7:0]:(k==5)?tx_seq[15:8]:
                      (k==6)?run_seq[7:0]:(k==7)?run_seq[15:8]:(k==8)?scenario:
                      (k==9)?phase:(k==10)?event_time[7:0]:(k==11)?event_time[15:8]:
                      (k==12)?event_time[23:16]:(k==13)?event_time[31:24]:
                      (k==14)?event_value[7:0]:(k==15)?event_value[15:8]:
                      (k==16)?event_value[23:16]:(k==17)?event_value[31:24]:
                      (k==18)?{5'b0,invalid,diag,ready}:8'h00;
                    frame_crc=crc16(frame_crc,b);
                end
                frame[20]<=frame_crc[7:0]; frame[21]<=frame_crc[15:8];
                tx_seq<=tx_seq+1'b1; tx_index<=0; tx_busy<=1;
            end else if (tx_busy && bit_index==0 && baud_count==0) begin
                if (tx_index<22) begin
                    tx_byte<=frame[tx_index]; shift_reg<={1'b1,frame[tx_index],1'b0};
                    uart_tx<=0; bit_index<=1; baud_count<=CLK_HZ/BAUD-1;
                end else tx_busy<=0;
            end else if (tx_busy && baud_count!=0) baud_count<=baud_count-1'b1;
            else if (tx_busy && baud_count==0 && bit_index!=0) begin
                if (bit_index<9) begin uart_tx<=shift_reg[bit_index]; bit_index<=bit_index+1'b1; baud_count<=CLK_HZ/BAUD-1; end
                else if (bit_index==9) begin uart_tx<=1; bit_index<=10; baud_count<=CLK_HZ/BAUD-1; end
                else begin tx_index<=tx_index+1'b1; bit_index<=0; baud_count<=0; end
            end
        end
    end

    function [15:0] crc16(input [15:0] c_in,input [7:0] d);
        integer n; reg [15:0] c;
        begin c=c_in^{d,8'h00}; for(n=0;n<8;n=n+1) c=c[15]?(c<<1)^16'h1021:(c<<1); crc16=c; end
    endfunction

    // Compact active-low FND status: scenario/phase/run low nibble/DIAG.
    reg [3:0] digit;
    always @* begin
        an=4'b1110;
        case (state)
            IDLE: digit=4'h0; BASELINE: digit=4'h1; OBSERVE: digit=4'h2;
            WAIT_READY,WAIT_NEXT: digit=4'h3; ABORTED: digit=4'he; default: digit=4'hf;
        endcase
        case (digit)
            0: seg=8'hc0; 1: seg=8'hf9; 2: seg=8'ha4; 3: seg=8'hb0;
            4: seg=8'h99; 5: seg=8'h92; 6: seg=8'h82; 7: seg=8'hf8;
            8: seg=8'h80; 9: seg=8'h90; 14: seg=8'h86; default: seg=8'hff;
        endcase
    end
endmodule
