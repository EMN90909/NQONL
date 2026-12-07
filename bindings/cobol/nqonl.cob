       IDENTIFICATION DIVISION.
       PROGRAM-ID. NQONLTEST.
       DATA DIVISION.
       WORKING-STORAGE SECTION.
       01 RES PIC S9(9) COMP-5.
       PROCEDURE DIVISION.
           CALL "nqonl_wasm_abi" RETURNING RES.
           IF RES NOT = 1
               STOP RUN RETURNING 1
           END-IF.
           DISPLAY "COBOL_NQONL_OK".
           STOP RUN.
