BEGIN {
    FS = " [|] "
    print "ОБЩИЙ ТЕКСТ: цифры — клиент 1, буквы — клиент 2."
    printf "Пауза клиентов: %s мс\n", pause_ms
    print "---------------------------------------------------------------"
    system("")
}
NF == 8 {
    event = $5
    gsub(/ /, "", event)

    if (event == "ERROR" || event == "MALFORMED") {
        printf "\nОшибка: %s\n", $8
        system("")
    }
    if (event != "DATA") next

    text = $8
    for (i = 1; i <= length(text); ++i) {
        c = substr(text, i, 1)
        if (c == "\\" && i < length(text)) {
            next_c = substr(text, i + 1, 1)
            if (next_c == "n") { c = "\n"; ++i }
            else if (next_c == "\\") { c = "\\"; ++i }
        }

        printf "%s", c
        if (c == "\n") column = 0
        else if (++column == 80) {
            printf "\n"
            column = 0
        }
    }
    system("")
}
END {
    if (column > 0) printf "\n"
}
