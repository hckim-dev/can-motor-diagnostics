`timescale 1ns / 1ps

module input_conditioner(
    input clk,
    input reset,
    input start,
    input [1:0] sw,
    input test_ready,
    input diag_fault,
    output ready,
    output ready_rise,
    output ready_fall,
    output diag,
    output diag_rise
    );

    // 외부 TEST_READY 입력 동기화용 플립플롭 2개
    (* ASYNC_REG = "TRUE" *) reg test_ready_ff1;
    (* ASYNC_REG = "TRUE" *) reg test_ready_ff2;

    // 외부 DIAG_FAULT 입력 동기화용 플립플롭 2개
    (* ASYNC_REG = "TRUE" *) reg diag_fault_ff1;
    (* ASYNC_REG = "TRUE" *) reg diag_fault_ff2;

    // 이전 클럭에서의 동기화 값
    reg ready_prev;
    reg diag_prev;

    // 리셋 초기값을 실제 입력 LOW로 오인하지 않도록 확인하는 신호
    reg [1:0] ready_sync_valid;
    reg [1:0] diag_sync_valid;
    reg ready_low_seen;
    reg diag_low_seen;

    always @(posedge clk) begin
        if (reset) begin
            test_ready_ff1 <= 1'b0;
            test_ready_ff2 <= 1'b0;
            diag_fault_ff1 <= 1'b0;
            diag_fault_ff2 <= 1'b0;

            ready_prev <= 1'b0;
            diag_prev <= 1'b0;
            ready_sync_valid <= 2'b00;
            diag_sync_valid <= 2'b00;
            ready_low_seen <= 1'b0;
            diag_low_seen <= 1'b0;
        end else begin
            // 외부 입력을 두 단계로 동기화
            test_ready_ff1 <= test_ready;
            test_ready_ff2 <= test_ready_ff1;

            diag_fault_ff1 <= diag_fault;
            diag_fault_ff2 <= diag_fault_ff1;

            // 이전 클럭의 동기화 값을 저장
            ready_prev <= test_ready_ff2;
            diag_prev <= diag_fault_ff2;

            // 동기화 단계가 지난 뒤 실제 LOW 입력을 확인
            ready_sync_valid <= {ready_sync_valid[0], 1'b1};
            diag_sync_valid <= {diag_sync_valid[0], 1'b1};

            if(ready_sync_valid[1] && !test_ready_ff2) begin
                ready_low_seen <= 1'b1;
            end

            if(diag_sync_valid[1] && !diag_fault_ff2) begin
                diag_low_seen <= 1'b1;
            end
        end
    end

    // 동기화된 입력 레벨 출력
    assign ready = test_ready_ff2;
    assign diag = diag_fault_ff2;

    // 입력 변화 시 한 클럭 동안 발생하는 에지 펄스
    assign ready_rise = ready_low_seen && test_ready_ff2 && !ready_prev;
    assign ready_fall = !test_ready_ff2 && ready_prev;
    assign diag_rise = diag_low_seen && diag_fault_ff2 && !diag_prev;
endmodule
