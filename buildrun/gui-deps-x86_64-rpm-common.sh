# shellcheck shell=bash
# 由 gui-deps336-x86_64-rpm.sh / gui-deps344-x86_64-rpm.sh 在设置好变量后 source。
# 调用前须设置: RPM_URLS
# 可选: DEPS_DISPLAY_NAME JFROG_RPM_BASE

# 校验依赖 RPM，失败则打印提示并以非 0 退出
require_deps_local() {
    [[ ${#RPM_URLS[@]} -gt 0 ]] || { echo "[ERROR] RPM_URLS 为空，无法校验依赖"; exit 1; }

    local label="${DEPS_DISPLAY_NAME:-依赖}"
    local deps_dir
    deps_dir=$(pwd)

    local missing=() empty=() invalid=()
    local fn url f valid
    local total_needed=${#RPM_URLS[@]}

    for url in "${RPM_URLS[@]}"; do
        fn=$(basename "$url")
        f="$fn"
        if [[ ! -e "$f" ]]; then
            missing+=("$fn")
            continue
        fi
        if [[ ! -f "$f" ]]; then
            invalid+=("$fn")
            continue
        fi
        if [[ ! -s "$f" ]]; then
            empty+=("$fn")
            continue
        fi
        valid=0
        if command -v rpm >/dev/null 2>&1 && rpm -qp "$f" >/dev/null 2>&1; then
            valid=1
        elif command -v file >/dev/null 2>&1 && file -b "$f" 2>/dev/null | grep -qi 'RPM'; then
            valid=1
        fi
        if (( valid == 0 )); then
            invalid+=("$fn")
        fi
    done

    local problem_count=$((${#missing[@]} + ${#empty[@]} + ${#invalid[@]}))
    if (( problem_count > 0 )); then
        echo "[ERROR] ${label} RPM 依赖检查失败"
        echo "  目录: ${deps_dir}"
        echo "  需要: ${total_needed} 个，问题: ${problem_count} 个"
        if [[ ${#missing[@]} -gt 0 ]]; then
            echo "  缺失文件:"
            for fn in "${missing[@]}"; do
                echo "    - ${fn}"
            done
        fi
        if [[ ${#empty[@]} -gt 0 ]]; then
            echo "  空文件:"
            for fn in "${empty[@]}"; do
                echo "    - ${fn}"
            done
        fi
        if [[ ${#invalid[@]} -gt 0 ]]; then
            echo "  无效 RPM（损坏或非 RPM 内容）:"
            for fn in "${invalid[@]}"; do
                echo "    - ${fn}"
            done
        fi
        echo ""
        echo "[HINT] 请将缺失/无效的 RPM 放入上述目录，文件名须与对应 gui-deps*-x86_64-rpm.sh 中 RPM_URLS 的 basename 一致。"
        if [[ -n "${JFROG_RPM_BASE:-}" ]]; then
            echo "[HINT] JFrog 备用源: ${JFROG_RPM_BASE}"
        fi
        exit 1
    fi

    echo "[OK] ${label} 依赖包齐全（${total_needed} 个）: ${deps_dir}"
}
