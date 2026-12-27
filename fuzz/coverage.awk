# GCC owns the line denominator for files it measured. LLVM includes
# declarations and continuation lines in its regions, so only supplement
# those files with hits. Keep every line in files measured only by LLVM.
function source(line, path) {
    path = substr(line, 4)
    if (root != "" && index(path, root "/") == 1)
        path = substr(path, length(root) + 2)
    sub(/^\.\//, "", path)
    return path
}
FILENAME == ARGV[1] {
    if (/^SF:/) file = source($0)
    if (/^DA:/) gcc[file] = 1
    next
}
/^SF:/ { shared = (source($0) in gcc); hits = 0 }
/^(BRDA|BRF|BRH):/ { next }
shared && /^DA:/ {
    split($0, fields, ",")
    if (fields[2] == 0) next
    hits++
}
shared && /^(LF|LH):/ { next }
shared && /^end_of_record/ {
    print "LF:" hits
    print "LH:" hits
}
{ print }
