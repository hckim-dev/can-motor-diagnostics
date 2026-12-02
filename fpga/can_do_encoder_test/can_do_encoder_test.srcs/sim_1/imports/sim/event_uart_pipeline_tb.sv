`timescale 1ns/1ps

module event_uart_pipeline_tb;
    localparam integer CLOCKS_PER_BIT = 4;

    reg clk = 1'b0;
    reg reset = 1'b1;
    always #5 clk = ~clk;

    reg event_valid = 1'b0;
    wire event_ready;
    reg [7:0] event_kind = 0;
    reg [15:0] run_seq = 0;
    reg [7:0] scenario = 0;
    reg [7:0] phase = 0;
    reg [31:0] tick_us = 0;
    reg [31:0] value = 0;
    reg [15:0] flags = 0;
    wire pipeline_overflow;
    wire uart_tx_pin;

    event_uart_pipeline #(
        .FIFO_DEPTH(2),
        .CLOCKS_PER_BIT(CLOCKS_PER_BIT),
        .INITIAL_TX_SEQ(16'd3)
    ) pipeline (
        .clk(clk),
        .reset(reset),
        .event_valid(event_valid),
        .event_ready(event_ready),
        .event_kind(event_kind),
        .run_seq(run_seq),
        .scenario(scenario),
        .phase(phase),
        .tick_us(tick_us),
        .value(value),
        .flags(flags),
        .overflow_latched(pipeline_overflow),
        .uart_tx_pin(uart_tx_pin)
    );

    reg fifo_push_valid = 1'b0;
    reg [7:0] fifo_push_data = 0;
    wire fifo_push_ready;
    wire fifo_pop_valid;
    wire [7:0] fifo_pop_data;
    reg fifo_pop_ready = 1'b0;
    wire fifo_overflow;

    event_fifo #(
        .WIDTH(8),
        .DEPTH(2)
    ) fifo_under_test (
        .clk(clk),
        .reset(reset),
        .push_valid(fifo_push_valid),
        .push_data(fifo_push_data),
        .push_ready(fifo_push_ready),
        .pop_valid(fifo_pop_valid),
        .pop_data(fifo_pop_data),
        .pop_ready(fifo_pop_ready),
        .overflow_latched(fifo_overflow)
    );

    reg [7:0] expected [0:21];
    reg [7:0] received;
    integer index;

    task fifo_push;
        input [7:0] data;
        begin
            @(negedge clk);
            fifo_push_data = data;
            fifo_push_valid = 1'b1;
            @(negedge clk);
            fifo_push_valid = 1'b0;
        end
    endtask

    task uart_read_byte;
        output [7:0] data;
        integer bit_index;
        begin
            @(negedge uart_tx_pin);
            repeat (CLOCKS_PER_BIT / 2) @(posedge clk);
            if (uart_tx_pin !== 1'b0)
                $fatal(1, "UART start bit is not low");
            for (bit_index = 0; bit_index < 8; bit_index = bit_index + 1) begin
                repeat (CLOCKS_PER_BIT) @(posedge clk);
                data[bit_index] = uart_tx_pin;
            end
            repeat (CLOCKS_PER_BIT) @(posedge clk);
            if (uart_tx_pin !== 1'b1)
                $fatal(1, "UART stop bit is not high");
        end
    endtask

    initial begin
        $display("TEST 2/3: event preservation and frame assembly");
        expected[0]  = 8'hA5;
        expected[1]  = 8'h5A;
        expected[2]  = 8'h01;
        expected[3]  = 8'h03;
        expected[4]  = 8'h03;
        expected[5]  = 8'h00;
        expected[6]  = 8'h01;
        expected[7]  = 8'h00;
        expected[8]  = 8'h02;
        expected[9]  = 8'h02;
        expected[10] = 8'h40;
        expected[11] = 8'h42;
        expected[12] = 8'h0F;
        expected[13] = 8'h00;
        expected[14] = 8'h00;
        expected[15] = 8'h00;
        expected[16] = 8'h00;
        expected[17] = 8'h00;
        expected[18] = 8'h01;
        expected[19] = 8'h00;
        expected[20] = 8'h9E;
        expected[21] = 8'hB0;

        repeat (4) @(posedge clk);
        reset = 1'b0;

        fifo_push(8'h11);
        fifo_push(8'h22);
        if (fifo_push_ready !== 1'b0)
            $fatal(1, "FIFO did not report full");

        fifo_push(8'h33);
        if (fifo_overflow !== 1'b1)
            $fatal(1, "FIFO overflow was not latched");
        if (fifo_pop_data !== 8'h11)
            $fatal(1, "FIFO oldest event was corrupted");

        @(negedge clk);
        fifo_pop_ready = 1'b1;
        fifo_push_valid = 1'b1;
        fifo_push_data = 8'h44;
        #1;
        if (fifo_push_ready !== 1'b1)
            $fatal(1, "FIFO rejected simultaneous pop and push");
        @(negedge clk);
        fifo_pop_ready = 1'b0;
        fifo_push_valid = 1'b0;

        if (fifo_pop_data !== 8'h22)
            $fatal(1, "FIFO order changed after simultaneous transfer");
        @(negedge clk);
        fifo_pop_ready = 1'b1;
        @(negedge clk);
        if (fifo_pop_data !== 8'h44)
            $fatal(1, "FIFO replacement event was not preserved");
        @(negedge clk);
        fifo_pop_ready = 1'b0;
        if (fifo_pop_valid !== 1'b0)
            $fatal(1, "FIFO did not become empty");

        event_kind = 8'd3;
        run_seq = 16'd1;
        scenario = 8'd2;
        phase = 8'd2;
        tick_us = 32'd1_000_000;
        value = 32'd0;
        flags = 16'd1;
        wait (event_ready);
        @(negedge clk);
        event_valid = 1'b1;
        @(negedge clk);
        event_valid = 1'b0;

        for (index = 0; index < 22; index = index + 1) begin
            uart_read_byte(received);
            if (received !== expected[index])
                $fatal(1, "Golden frame mismatch at byte %0d: %02x != %02x",
                       index, received, expected[index]);
        end

        if (pipeline_overflow !== 1'b0)
            $fatal(1, "Pipeline overflowed during one-frame test");

        $display("PASS 2/3: FIFO order/overflow, 22-byte golden frame, CRC, UART 8N1");
        $finish;
    end

    initial begin
        #200_000;
        $fatal(1, "Simulation timeout");
    end
endmodule
