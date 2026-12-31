*** Settings ***
Documentation       Every test starts with a new board: erased flash and our bootloader.
...                 A test puts images into the slots, switches the power on and reads
...                 what the board prints on its serial port.
Library             OperatingSystem
Test Setup          Take A New Board
# In real time. If a bug sends the CPU into the wild, the test must still end.
Test Timeout        3 minutes

*** Variables ***
${SLOT_A}           ${0x08040000}
${SLOT_B}           ${0x08060000}
# Renode cannot save a snapshot while our Python code listens to the bus.
${CREATE_SNAPSHOT_ON_FAIL}    False

*** Test Cases ***
The First Start Runs Version 1
    Put Into Slot A          signed_v1.bin
    Power Cycle
    Should Print             BOOT: start, oldest allowed version is 0
    Should Print             BOOT: slot A is good, version 1
    Should Print             BOOT: slot B refused: no image here
    Should Print             APP: version 1 is running

The App Works After The Jump
    [Documentation]    The LED blinks from an interrupt, so the vector table is right.
    ...                The count is right, so startup.c prepared the RAM.
    Create LED Tester        sysbus.gpioPortD.UserLED
    Put Into Slot A          signed_v1.bin
    Power Cycle
    Should Print             APP: 4 blinks
    Should Print             APP: 8 blinks
    Assert LED Is Blinking   testDuration=4    onDuration=0.5    offDuration=0.5

A Good Update Is Installed
    Run Version 1 And Receive    signed_v2.bin
    Should Print             BOOT: start, oldest allowed version is 1
    Should Print             BOOT: slot B is good, version 2
    Should Print             BOOT: copying slot B to slot A
    Should Print             BOOT: slot A is good, version 2
    Should Print             APP: version 2 is running
    Flash Operations Should Be    ${OPERATIONS_OF_UPDATE}
    # The app must find FLASH_CR locked, with no other bit left on.
    ${flash_cr}=             Execute Command    sysbus ReadDoubleWord 0x40023C10
    Should Be Equal As Integers    ${flash_cr}    0x80000000

A Normal Start Writes Nothing To Flash
    [Documentation]    Flash wears out after about 10000 erases. A start must cost none.
    Run Version 1 And Receive    signed_v2.bin
    Should Print             APP: version 2 is running
    Power Cycle
    Should Print             BOOT: start, oldest allowed version is 2
    Should Print             BOOT: slot B refused: version is not new enough
    Should Print             APP: version 2 is running
    Flash Operations Should Be    0

Two Updates In A Row Work
    Run Version 1 And Receive    signed_v2.bin
    Should Print             APP: version 2 is running
    Put Into Slot B          signed_v3.bin
    Power Cycle
    Should Print             APP: version 3 is running
    Power Cycle
    Should Print             BOOT: start, oldest allowed version is 3
    Should Print             APP: version 3 is running

A Changed Image Is Refused
    [Documentation]    Flip one single bit, at many different places of the image.
    FOR    ${offset}    IN RANGE    0    ${SIZE_OF_V2}    37
        Run Version 1 And Receive    signed_v2.bin
        Flip One Bit In Slot B    ${offset}
        Power Cycle
        Should Print             BOOT: slot B refused
        Should Print             APP: version 1 is running
    END

An Image With A Wrong Key Is Refused
    Run Version 1 And Receive    wrong_key_v2.bin
    Should Print             BOOT: slot B refused: wrong signature
    Should Print             APP: version 1 is running

An Old Version Is Refused
    [Documentation]    Version 1 has a perfect signature. It is only too old.
    Put Into Slot A          signed_v2.bin
    Power Cycle
    Should Print             APP: version 2 is running
    Put Into Slot B          signed_v1.bin
    Power Cycle
    Should Print             BOOT: start, oldest allowed version is 2
    Should Print             BOOT: slot B refused: version is not new enough
    Should Print             APP: version 2 is running

An Old Version In Slot A Is Refused Too
    [Documentation]    An attacker writes version 1 straight into slot A.
    Put Into Slot A          signed_v2.bin
    Power Cycle
    Should Print             APP: version 2 is running
    Put Into Slot A          signed_v1.bin
    Power Cycle
    Should Print             BOOT: slot A refused: version is not new enough
    Should Stop Safely       no firmware can be trusted

A Damaged Header Is Refused
    [Template]    Version 1 Should Survive A Header With
    # what is damaged                    offset    new value                  the answer
    a wrong signature                    0         0x00000000                 wrong signature
    a wrong magic number                 64        0x12345678                 no image here
    an erased magic number               64        0xFFFFFFFF                 no image here
    a higher version                     68        9                          wrong signature
    size zero                            72        0                          impossible size
    a size that is one word too small    72        ${SIZE_OF_V2 - 512 - 4}    wrong signature
    the largest possible size            72        130560                     wrong signature
    one byte more than the largest       72        130561                     impossible size
    a size of 4 GB                       72        0xFFFFFFFF                 impossible size
    a changed filler                     76        0                          wrong signature

A Power Cut In Any Flash Operation Is Harmless
    [Documentation]    Install version 2 again and again. Each time the power fails in
    ...                the middle of another flash operation, until every one had its
    ...                turn. After every cut the board must finish the update by itself.
    [Timeout]          30 minutes
    FOR    ${number}    IN RANGE    1    ${OPERATIONS_OF_UPDATE} + 1
        Erase Version Counter
        Put Into Slot A          signed_v1.bin
        Put Into Slot B          signed_v2.bin
        Power Cycle
        Cut Power In Operation    ${number}
        Power Cycle
        Should Print             APP: version 2 is running
        No Flash Rule Should Be Broken
        Power Cycle
        Should Print             BOOT: start, oldest allowed version is 2
        Should Print             APP: version 2 is running
    END

Many Power Cuts In A Row Are Harmless
    Put Into Slot A          signed_v1.bin
    Put Into Slot B          signed_v2.bin
    # Three cuts during the erase, then three during the copy, the last one in its
    # last word.
    ${last_word}=            Evaluate    ${OPERATIONS_OF_UPDATE} - 2
    FOR    ${number}    IN    1    1    1    2    200    ${last_word}
        Power Cycle
        Cut Power In Operation    ${number}
    END
    # The first cut here hits the first word of the counter record. After that, slot
    # A is complete and only the counter is left, so that word is operation 1.
    FOR    ${number}    IN    ${last_word + 1}    1    1    1
        Power Cycle
        Cut Power In Operation    ${number}
    END
    Power Cycle
    Should Print             APP: version 2 is running
    No Flash Rule Should Be Broken
    Power Cycle
    Should Print             BOOT: start, oldest allowed version is 2

A Worn Out Flash Cell Is Noticed
    [Documentation]    One bit of the copy is wrong, but the power stays on.
    Put Into Slot A          signed_v1.bin
    Put Into Slot B          signed_v2.bin
    Power Cycle
    Execute Command          wear_out_operation 100
    Should Print             BOOT: flash error while copying
    Should Print             BOOT: slot A refused: wrong signature
    Should Stop Safely       no firmware can be trusted
    # Slot B is still good, so the next start simply tries again.
    Power Cycle
    Should Print             APP: version 2 is running

A Broken Slot A Is Repaired From Slot B
    Run Version 1 And Receive    signed_v2.bin
    Should Print             APP: version 2 is running
    Execute Command          sysbus WriteDoubleWord ${SLOT_A + 600} 0
    Power Cycle
    Should Print             BOOT: slot A refused: wrong signature
    Should Print             BOOT: slot B is good, version 2
    Should Print             APP: version 2 is running

Two Bad Slots Mean A Safe Stop
    Put Into Slot A          wrong_key_v2.bin
    Put Into Slot B          wrong_key_v2.bin
    Power Cycle
    Should Print             BOOT: slot A refused: wrong signature
    Should Print             BOOT: slot B refused: wrong signature
    Should Stop Safely       no firmware can be trusted

A Full Version Counter Means A Safe Stop
    [Documentation]    Without a working counter an old version could come back later.
    Execute Command          sysbus.flash SetRange 0x8000 0x4000 0x00
    Put Into Slot A          signed_v1.bin
    Power Cycle
    Should Print             BOOT: slot A is good, version 1
    Should Stop Safely       the version counter cannot be raised

*** Keywords ***
Take A New Board
    Renode Test Setup
    # Renode wants a backslash before every space in a path.
    ${here}=                 Replace String    ${CURDIR}    ${SPACE}    \\${SPACE}
    Set Test Variable        ${BUILD}    ${here}/../build
    # These numbers depend on the compiler, so ask the file. One update is one erase,
    # then the image word by word, then the two words of a counter record.
    ${size}=                 Get File Size    ${CURDIR}/../build/signed_v2.bin
    Set Test Variable        ${SIZE_OF_V2}    ${size}
    ${operations}=           Evaluate    1 + ${size} // 4 + 2
    Set Test Variable        ${OPERATIONS_OF_UPDATE}    ${operations}
    Execute Command          include @${here}/board.resc
    Execute Command          include @${here}/strict_flash.py
    # Do not wait in real time while the simulated chip sleeps.
    Execute Command          emulation SetGlobalAdvanceImmediately true
    Create Terminal Tester    sysbus.usart2    timeout=5    defaultPauseEmulation=true

Power Cycle
    Execute Command          power_cycle

Put Into Slot A
    [Arguments]    ${image}
    Execute Command          sysbus LoadBinary @${BUILD}/${image} ${SLOT_A}

Put Into Slot B
    [Arguments]    ${image}
    Execute Command          sysbus LoadBinary @${BUILD}/${image} ${SLOT_B}

Erase Version Counter
    Execute Command          sysbus.flash SetRange 0x8000 0x4000 0xFF

Run Version 1 And Receive
    [Documentation]    How the image travels to the board is not part of this project.
    ...                So the test puts it into slot B, as an app would after a download.
    [Arguments]    ${image}
    Put Into Slot A          signed_v1.bin
    Power Cycle
    Should Print             APP: version 1 is running
    Put Into Slot B          ${image}
    Power Cycle

Flip One Bit In Slot B
    [Arguments]    ${offset}
    ${address}=              Evaluate    ${SLOT_B} + ${offset}
    ${old}=                  Execute Command    sysbus ReadByte ${address}
    ${new}=                  Evaluate    int($old, 16) ^ 0x10
    Execute Command          sysbus WriteByte ${address} ${new}

Version 1 Should Survive A Header With
    [Arguments]    ${what}    ${offset}    ${value}    ${answer}
    Run Version 1 And Receive    signed_v2.bin
    ${address}=              Evaluate    ${SLOT_B} + ${offset}
    Execute Command          sysbus WriteDoubleWord ${address} ${value}
    Power Cycle
    Should Print             BOOT: slot B refused: ${answer}
    Should Print             APP: version 1 is running

Cut Power In Operation
    [Arguments]    ${number}
    Execute Command          cut_power_in_operation ${number}
    Execute Command          emulation RunFor "1"
    ${dead}=                 Execute Command    cpu IsHalted
    Should Contain           ${dead}    True    The power was not cut
    Flash Operations Should Be    ${number}

Flash Operations Should Be
    [Documentation]    If the bootloader broke a flash rule, this shows the rule instead.
    [Arguments]    ${number}
    ${report}=               Execute Command    flash_operations
    Should Be Equal As Strings    ${report.strip()}    ${number}

No Flash Rule Should Be Broken
    ${report}=               Execute Command    flash_operations
    Should Not Contain       ${report}    BROKEN RULE

Should Print
    [Arguments]    ${line}
    Wait For Line On Uart    ${line}

Should Stop Safely
    [Documentation]    The reason on the serial port, the red LED on, and no app.
    [Arguments]    ${reason}
    Should Print             BOOT: STOP, ${reason}
    Should Not Be On Uart    APP:    timeout=1
    ${pins}=                 Execute Command    sysbus ReadDoubleWord 0x40020C14
    Should Be Equal As Integers    ${pins}    0x4000    The red LED on PD14 is off
