`timescale 1ns/1ps

module top_tb;
    localparam integer CLOCKS_PER_BIT = 4;

    reg clk = 1'b0;
    reg reset = 1'b1;
    reg [2:0] sw = 3'd0;
    reg btnU = 1'b0;
    reg btnD = 1'b0;
    wire uart_tx;
    wire [3:0] an;
    wire [7:0] seg;
    wire [15:0] led;

    reg [7:0] expected [0:21];
    reg [7:0] received;
    integer index;

    always #5 clk = ~clk;

    top #(
        .CLOCK_HZ(100_000),
        .CLOCKS_PER_BIT(CLOCKS_PER_BIT),
        .INITIAL_TX_SEQ(16'd3)
    ) dut (
        .clk(clk),
        .reset(reset),
        .sw(sw),
        .btnU(btnU),
        .btnD(btnD),
        .uart_tx(uart_tx),
        .an(an),
        .seg(seg),
        .led(led)
    );

    task check_display;
        input [2:0] state;
        input [15:0] expected_data;
        begin
            @(negedge clk);
            sw = state;
            repeat (3) @(posedge clk);
            #1;
            if (dut.board_display.u_fnd_digit_display.display_data !== expected_data)
                $fatal(1, "FND state %0d mismatch: %04x != %04x", state,
                       dut.board_display.u_fnd_digit_display.display_data,
                       expected_data);
        end
    endtask

    task press_btn_u;
        begin
            @(negedge clk);
            btnU = 1'b1;
            repeat (4) @(posedge clk);
            @(negedge clk);
            btnU = 1'b0;
            repeat (4) @(posedge clk);
        end
    endtask

    task uart_read_byte;
        output [7:0] data;
        integer bit_index;
        begin
            @(negedge uart_tx);
            repeat (CLOCKS_PER_BIT / 2) @(posedge clk);
            if (uart_tx !== 1'b0)
                $fatal(1, "UART start bit is not low");
            for (bit_index = 0; bit_index < 8; bit_index = bit_index + 1) begin
                repeat (CLOCKS_PER_BIT) @(posedge clk);
                data[bit_index] = uart_tx;
            end
            repeat (CLOCKS_PER_BIT) @(posedge clk);
            if (uart_tx !== 1'b1)
                $fatal(1, "UART stop bit is not high");
        end
    endtask

    initial begin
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

        check_display(3'd0, 16'hFFFA);
        check_display(3'd1, 16'hFFFB);
        check_display(3'd2, 16'hFFFC);
        check_display(3'd3, 16'hFFFD);

        @(negedge clk);
        btnD = 1'b1;
        repeat (3) @(posedge clk);
        #1;
        if (led[2] !== 1'b1 ||
            dut.board_display.u_fnd_digit_display.display_data !== 16'hE002)
            $fatal(1, "BTND did not select E002");
        @(negedge clk);
        btnD = 1'b0;
        repeat (3) @(posedge clk);

        fork
            press_btn_u();
            begin
                for (index = 0; index < 22; index = index + 1) begin
                    uart_read_byte(received);
                    if (received !== expected[index])
                        $fatal(1, "Golden frame mismatch at byte %0d: %02x != %02x",
                               index, received, expected[index]);
                end
            end
        join

        if (led[1] !== 1'b0)
            $fatal(1, "One event unexpectedly overflowed the FIFO");

        for (index = 0; index < 24; index = index + 1)
            press_btn_u();
        repeat (3) @(posedge clk);
        #1;
        if (led[1] !== 1'b1)
            $fatal(1, "Rapid events did not latch FIFO overflow");
        if (dut.board_display.u_fnd_digit_display.display_data !== 16'hE001)
            $fatal(1, "FIFO overflow did not select E001");

        btnD = 1'b1;
        repeat (3) @(posedge clk);
        #1;
        if (dut.board_display.u_fnd_digit_display.display_data !== 16'hE001)
            $fatal(1, "E001 did not keep priority over E002");

        $display("PASS: top FND states, E002, 22-byte UART frame, FIFO overflow/E001");
        $finish;
    end

    initial begin
        #200_000;
        $fatal(1, "Simulation timeout");
    end
endmodule
