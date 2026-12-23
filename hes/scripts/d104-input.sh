export LC_ALL=C TMPDIR=/private/tmp
printf 'D64 D87 TMPFS 8M UID %s\n' "$EUID"
msg=$(/sbin/mount_tmpfs -o nosuid,nodev,noexec -s 8388608 "$TMPDIR" 2>&1)
rc=$?
printf 'D64 MOUNT RC %s %.40s\n' "$rc" "${msg: -40}"
if ((rc)); then
    printf 'D64 ERR %.48s\n' "$msg"
    exit 1
fi
umask 077
set -C
start=$SECONDS
worker=
n=0
ok=0
for key in kern.hes_display kern.hes_display kern.hes_display; do
    n=$((n+1))
    case $n in 1) target=0 ;; 2) target=40 ;; 3) target=90 ;; esac
    for tick in {1..20}; do
        ((SECONDS-start >= target)) && break
        printf 'D64 D87 SEC %s D104 OK %s\n' "$((SECONDS-start))" "$ok"
        /bin/sleep 5 || exit 6
    done
    printf '%s %s\n' "$$" "$key" > "$TMPDIR/request$n" || exit 4
    for tick in {1..10}; do
        if [[ -s $TMPDIR/reply$n ]] && read -r pid parent client name rc value < "$TMPDIR/reply$n"; then
            [[ $parent == 1 && $client == $$ && $name == "$key" && $rc == 0 && -n $value && $pid == "${worker:-$pid}" ]] || break
            worker=$pid
            ok=$((ok+1))
            break
        fi
        /bin/sleep 1 || exit 7
    done
    printf 'D64 D104 N %s OK %s RC %s VAL %.30s\n' "$n" "$ok" "${rc:-NONE}" "${value:-NONE}"
    values[$n]=${value:-NONE}
    unset rc value
done
printf 'D64 D104 EARLY %s\n' "${values[1]}"
printf 'D64 D104 LATE %s\n' "${values[3]}"
printf 'D64 D87 D104 SEC %s OK %s PID %s\n' "$((SECONDS-start))" "$ok" "${worker:-NONE}"
[[ $ok == 3 ]]
