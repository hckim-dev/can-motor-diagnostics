`timescale 1ns / 1ps

// Test area 3/3: active-low Basys3 four-digit status display.
module tb_fnd_controller;
    reg clk=1'b0, reset=1'b1, tick=1'b0, dp_enable=1'b0;
    reg [13:0] in_data=14'd1;
    wire [3:0] an;
    wire [7:0] seg;

    fnd_controller dut(
        .clk(clk), .reset(reset), .tick(tick), .in_data(in_data),
        .dp_enable(dp_enable), .an(an), .seg(seg)
    );

    always #5 clk=~clk;

    task digit_tick;
        begin
            @(negedge clk); tick=1'b1;
            @(posedge clk); #1;
            @(negedge clk); tick=1'b0;
            #1;
        end
    endtask

    task expect_digit;
        input [3:0] expected_an;
        input [7:0] expected_seg;
        input [8*32-1:0] label;
        begin
            if (an !== expected_an || seg !== expected_seg)
                $fatal(1, "FND %0s: an=%b seg=%02x, expected an=%b seg=%02x",
                       label, an, seg, expected_an, expected_seg);
        end
    endtask

    initial begin
        $display("TEST 3/3: FND state and error display");
        repeat (3) @(negedge clk);
        in_data=14'd0;
        reset=1'b0;
        #1;
        // STOP renders S on the rightmost active-low digit.
        expect_digit(4'b1110, 8'h92, "STOP/S");
        digit_tick(); expect_digit(4'b1101, 8'hff, "blank hundreds");
        digit_tick(); expect_digit(4'b1011, 8'hff, "blank tens");
        digit_tick(); expect_digit(4'b0111, 8'hff, "blank thousands");

        in_data=14'd1;
        digit_tick(); expect_digit(4'b1110, 8'h8c, "PAUSE/P");
        in_data=14'd2;
        digit_tick(); expect_digit(4'b1101, 8'hff, "RUN blank digit");
        digit_tick(); expect_digit(4'b1011, 8'hff, "RUN blank digit with DP off");
        digit_tick(); expect_digit(4'b0111, 8'hff, "RUN blank thousands");
        digit_tick(); expect_digit(4'b1110, 8'haf, "RUN/r");
        in_data=14'd3;
        digit_tick(); expect_digit(4'b1101, 8'hff, "DONE blank digit");
        digit_tick(); expect_digit(4'b1011, 8'hff, "DONE blank digit");
        digit_tick(); expect_digit(4'b0111, 8'hff, "DONE blank thousands");
        digit_tick(); expect_digit(4'b1110, 8'ha1, "DONE/d");

        in_data=14'd4;
        digit_tick(); expect_digit(4'b1101, 8'hc0, "E001 tens");
        digit_tick(); expect_digit(4'b1011, 8'hc0, "E001 hundreds");
        digit_tick(); expect_digit(4'b0111, 8'h86, "E001 leading E");
        digit_tick(); expect_digit(4'b1110, 8'hf9, "E001 final 1");
        in_data=14'd5;
        dp_enable=1'b1;
        digit_tick(); expect_digit(4'b1101, 8'hc0, "E002 tens");
        digit_tick(); expect_digit(4'b1011, 8'h40, "E002 hundreds and DP on");
        dp_enable=1'b0;
        digit_tick(); expect_digit(4'b0111, 8'h86, "E002 leading E");
        digit_tick(); expect_digit(4'b1110, 8'ha4, "E002 final 2");

        $display("PASS 3/3: active-low scan, S/P/r/d, E001/E002 and decimal point");
        $finish;
    end

    initial begin
        #10000;
        $fatal(1, "tb_fnd_controller timeout");
    end
endmodule
