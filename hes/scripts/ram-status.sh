release=$(/usr/sbin/sysctl -n kern.osrelease 2>/dev/null) || release=NA
cpus=$(/usr/sbin/sysctl -n hw.ncpu 2>/dev/null) || cpus=NA
mem=$(/usr/sbin/sysctl -n hw.memsize 2>/dev/null) || mem=NA
case "$mem" in ''|*[!0-9]*) mem=NA ;; *) mem=$((mem/1048576)) ;; esac
printf 'D64 DARWIN %.18s CPU %.6s RAM %.8s MB\n' "$release" "$cpus" "$mem"
# Keep unsupported XNU keys optional. Report active cores separately from capacity.
cpu_info=$(/usr/sbin/sysctl -i hw.pagesize vm.pagesize vm.native_hw_pagesize hw.activecpu hw.logicalcpu_max hw.physicalcpu hw.nperflevels hw.perflevel0.logicalcpu hw.perflevel1.logicalcpu hw.cpufrequency kern.sched 2>/dev/null) || :
while IFS= read -r cpu_line; do
    [[ -n $cpu_line ]] && printf 'D64 CPU %.64s\n' "$cpu_line"
done <<< "${cpu_info:-unavailable}"
blocks=0
raw=0
first=NONE
for node in /dev/disk[0-9]*; do
    [[ -b $node ]] || continue
    ((blocks)) || first=${node##*/}
    blocks=$((blocks+1))
done
for node in /dev/rdisk[0-9]*; do
    [[ -c $node ]] && raw=$((raw+1))
done
printf 'D64 DEV BLOCK %s RAW %s FIRST %.16s\n' "$blocks" "$raw" "$first"
