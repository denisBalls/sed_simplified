#!/bin/sh
# Запуск: sh test.sh ./sed_simplified   (или через make test)

PROG=${1:-./sed_simplified} # путь к программе
failed=0 # сколько тестов не прошло

# check ВХОД КОМАНДА ОЖИДАЕМО: запускает программу и сравнивает файл с ожидаемым через diff
check() {
    printf '%b' "$1" > test_in.txt       # входной файл
    printf '%b' "$3" > test_expected.txt # файл-эталон
    "$PROG" test_in.txt "$2"             # запускаем программу
    if diff test_expected.txt test_in.txt > /dev/null; then
        echo "ok   : $2"
    else
        echo "FAIL : $2"
        failed=1
    fi
}

# check_error ВХОД КОМАНДА: программа должна вернуть код 1, а файл не должен измениться
check_error() {
    printf '%b' "$1" > test_in.txt
    cp test_in.txt test_copy.txt         # копия, чтобы проверить, что файл не изменился
    "$PROG" test_in.txt "$2" 2> /dev/null
    code=$?
    if [ "$code" -eq 1 ] && diff test_copy.txt test_in.txt > /dev/null; then
        echo "ok   : ошибка для '$2'"
    else
        echo "FAIL : ошибка для '$2'"
        failed=1
    fi
}

echo "====== Замена (s) ======"
check 'hello world\n'    's/world/there/'  'hello there\n'
check 'id=12 x=3\n'      's/[0-9]+/N/'     'id=N x=N\n'
check 'aba\n'            's/a/aa/'         'aabaa\n'
check 'old text\n'       's/old//'         ' text\n'
check 'hello\n'          's/zzz/y/'        'hello\n'

echo "====== Удаление (d) ======"
check 'DEBUG a\nok\nDEBUG b\n'  '/^DEBUG/d'  'ok\n'
check 'a\nb\n'                  '/zzz/d'      'a\nb\n'
check 'a\n\nb\n\n'              '/^$/d'       'a\nb\n'

echo "====== Особые файлы ======"
check ''             's/a/b/'    ''
check ''             '/a/d'      ''
check '\n\n'         's/^/>/'    '>\n>\n'
check 'a\nb'         's/b/c/'    'a\nc'
check 'a\nDEBUG x'   '/^DEBUG/d' 'a\n'

echo "====== Пустые совпадения ======"
check 'abc\n'   's/^/> /'   '> abc\n'
check 'abc\n'   's/b*/-/'   '-a-c-\n'
check 'abc\n'   's/$/!/'    'abc!\n'
check 'xxa\n'   's/x*/-/'   '-a-\n'

echo "====== Ошибки (файл не должен измениться) ======"
check_error 'abc\n'  's//x/'
check_error 'abc\n'  '//d'
check_error 'abc\n'  's/(/x/'
check_error 'abc\n'  '/[a/d'
check_error 'abc\n'  'x/a/b/'
check_error 'abc\n'  's/a/b'
check_error 'abc\n'  's/a/b/c/'
check_error 'abc\n'  's/a/b/g'

echo "====== Ошибки запуска ======"
"$PROG" 2> /dev/null;                     echo "без аргументов, код: $? (ожидается 1)"
"$PROG" test_in.txt 2> /dev/null;         echo "без команды, код: $? (ожидается 1)"
"$PROG" no_such_file.txt 's/a/b/' 2> /dev/null; echo "нет файла, код: $? (ожидается 1)"

echo "====== Ошибка записи ======"
if [ "$(id -u)" -eq 0 ]; then
    echo "пропущено: запущено от root, права доступа не действуют"
else
    printf 'abc\n' > test_in.txt
    chmod 444 test_in.txt                 # файл только для чтения
    "$PROG" test_in.txt 's/a/X/' 2> /dev/null
    echo "файл только для чтения, код: $? (ожидается 1), содержимое: $(cat test_in.txt) (ожидается abc)"
    chmod 644 test_in.txt
fi

rm -f test_in.txt test_expected.txt test_copy.txt # убираем временные файлы
[ "$failed" -eq 0 ] # код 0, только если все тесты прошли
