`timescale 1ns / 1ps

module real_test_demo #(
    parameter integer CLOCK_HZ = 100_000_000,
    parameter integer CLOCKS_PER_BIT = 868,
    parameter integer DEBOUNCE_CYCLES = CLOCK_HZ / 50,
    parameter integer PWM_PERIOD = CLOCK_HZ / 10_000,
    parameter integer PWM_ON = PWM_PERIOD,
    parameter integer REAL_LIMIT = CLOCK_HZ,
    parameter integer REAL_SAMPLE_PERIOD = CLOCK_HZ / 20_000,
    parameter integer TEST_SAMPLE_PERIOD = CLOCK_HZ / 16,
    parameter integer REPORT_PERIOD = CLOCK_HZ / 10
) (
    input wire clk,
    input wire reset,
    input wire mode_test,
    input wire btn_start,
    input wire btn_stop,
    input wire encoder_a,
    input wire encoder_b,
    output wire motor_pwm,
    output wire uart_tx_pin,
    output wire motor_active_led,
    output wire test_mode_led
);
    // The external mode input is pulled HIGH. Until it settles, motor drive is disabled.
    (* ASYNC_REG = "TRUE" *) reg [1:0] mode_sync = 2'b11;
    (* ASYNC_REG = "TRUE" *) reg [1:0] start_sync = 2'b11;
    (* ASYNC_REG = "TRUE" *) reg [1:0] stop_sync = 2'b11;
    (* ASYNC_REG = "TRUE" *) reg [1:0] reset_sync = 2'b11;
    (* ASYNC_REG = "TRUE" *) reg [1:0] a_sync = 2'b00;
    (* ASYNC_REG = "TRUE" *) reg [1:0] b_sync = 2'b00;
    always @(posedge clk) begin
        mode_sync <= {mode_sync[0], mode_test};
        start_sync <= {start_sync[0], btn_start};
        stop_sync <= {stop_sync[0], btn_stop};
        reset_sync <= {reset_sync[0], reset};
        a_sync <= {a_sync[0], encoder_a};
        b_sync <= {b_sync[0], encoder_b};
    end

    reg stable_test = 1, stable_start = 1, start_armed = 0;
    reg [31:0] mode_count = 0, button_count = 0;
    wire mode_changing = mode_sync[1] != stable_test;
    wire stop = stop_sync[1];
    wire clear = reset_sync[1];
    wire new_press = stable_start && start_armed;

    always @(posedge clk) begin
        if (clear) begin
            stable_test <= 1;
            stable_start <= 1;
            start_armed <= 0;
            mode_count <= 0;
            button_count <= 0;
        end else begin
            if (!mode_changing)
                mode_count <= 0;
            else if (mode_count == DEBOUNCE_CYCLES - 1) begin
                stable_test <= mode_sync[1];
                mode_count <= 0;
            end else
                mode_count <= mode_count + 1;

            if (start_sync[1] == stable_start)
                button_count <= 0;
            else if (button_count == DEBOUNCE_CYCLES - 1) begin
                stable_start <= start_sync[1];
                button_count <= 0;
            end else
                button_count <= button_count + 1;

            if (mode_changing || stop || new_press)
                start_armed <= 0;
            else if (!stable_start && !start_sync[1])
                start_armed <= 1;
        end
    end

    reg running = 0, finished = 0;
    reg [31:0] run_clock = 0, pwm_clock = 0, sample_clock = 0;
    reg [127:0] samples = 0;
    reg [6:0] sample_count = 0;
    wire drive = running && !stable_test && !mode_sync[1] &&
                 start_sync[1] && !stop && !clear;
    assign motor_pwm = drive && pwm_clock < PWM_ON;
    assign motor_active_led = drive;
    assign test_mode_led = stable_test;

    function [1:0] quadrature;
        input [1:0] phase;
        begin
            case (phase)
                0: quadrature = 2'b00;
                1: quadrature = 2'b01;
                2: quadrature = 2'b11;
                3: quadrature = 2'b10;
            endcase
        end
    endfunction

    always @(posedge clk) begin
        if (clear || mode_changing || stop) begin
            running <= 0;
            finished <= 0;
            run_clock <= 0;
            pwm_clock <= 0;
            sample_clock <= 0;
            sample_count <= 0;
            samples <= 0;
        end else if (stable_test) begin
            if (new_press && !running) begin
                running <= 1;
                finished <= 0;
                sample_clock <= 0;
                sample_count <= 0;
                samples <= 0;
            end else if (running) begin
                if (sample_clock == TEST_SAMPLE_PERIOD - 1) begin
                    sample_clock <= 0;
                    samples <= {samples[125:0], sample_count >= 32 ?
                                2'b10 : quadrature(sample_count[3:2])};
                    sample_count <= sample_count + 1;
                    if (sample_count == 63) begin
                        running <= 0;
                        finished <= 1;
                    end
                end else
                    sample_clock <= sample_clock + 1;
            end
        end else begin
            if (new_press && !running && start_sync[1]) begin
                running <= 1;
                run_clock <= 0;
                pwm_clock <= 0;
            end else if (running) begin
                if (!start_sync[1] || run_clock == REAL_LIMIT - 1)
                    running <= 0;
                else begin
                    run_clock <= run_clock + 1;
                    pwm_clock <= pwm_clock == PWM_PERIOD - 1 ? 0 : pwm_clock + 1;
                end
            end

            if (sample_clock == REAL_SAMPLE_PERIOD - 1) begin
                sample_clock <= 0;
                samples <= {samples[125:0], a_sync[1], b_sync[1]};
                if (sample_count < 64)
                    sample_count <= sample_count + 1;
            end else
                sample_clock <= sample_clock + 1;
        end
    end

    // 22 bytes: A5 5A | version | flags | sample count | 16 sample bytes | XOR.
    // The serial link only reports observations. It never enables motor drive.
    reg [31:0] report_clock = 0;
    reg [167:0] packet = 0;
    reg [4:0] bytes_left = 0;
    reg [7:0] checksum = 0;
    wire tx_ready;
    wire [7:0] flags = {5'b0, stable_test && finished, running, stable_test};
    wire [7:0] next_byte = bytes_left == 1 ? checksum : packet[167:160];
    uart_tx #(.CLOCKS_PER_BIT(CLOCKS_PER_BIT)) serial (
        .clk(clk), .reset(clear), .byte_valid(bytes_left != 0),
        .byte_data(next_byte), .byte_ready(tx_ready), .tx(uart_tx_pin)
    );

    always @(posedge clk) begin
        if (clear) begin
            report_clock <= 0;
            bytes_left <= 0;
            checksum <= 0;
        end else if (report_clock == REPORT_PERIOD - 1 && bytes_left == 0) begin
            report_clock <= 0;
            packet <= {16'hA55A, 8'd1, flags, 1'b0, sample_count, samples};
            bytes_left <= 22;
            checksum <= 0;
        end else begin
            if (report_clock < REPORT_PERIOD - 1)
                report_clock <= report_clock + 1;
            if (bytes_left != 0 && tx_ready) begin
                packet <= {packet[159:0], 8'd0};
                bytes_left <= bytes_left - 1;
                checksum <= checksum ^ next_byte;
            end
        end
    end
endmodule
