#!/bin/bash

export PROJECT_ROOT=$(pwd)
export HOVER_SDK_ROOT=${PROJECT_ROOT}/sdk

# QRL ENV
export QRL_SDK_ROOT=${HOVER_SDK_ROOT}/qrl_sdk/hover_drone_sdk

PKG_DOWNLOAD_URL="https://ci.zerozero.cn/view/QRB5165/job/QRB5165_QRL_SDK/lastSuccessfulBuild/artifact"

function check_package_md5() {
  # 检查传入参数的数量是否正确
  if [ $# -ne 2 ]; then
    echo "Usage: check_md5 md5_file pkg_file"
    return -1
  fi

  md5_file="$1" # 第一个参数为 hexagon.tar.md5 文件路径
  pkg_file="$2" # 第二个参数为 hexagon.tar 文件路径

  # 检查传入的文件是否存在
  if [ ! -f "$md5_file" ] || [ ! -f "$pkg_file" ]; then
    return -1
  fi

  # 从 hexagon.tar.md5 文件中读取 MD5 值
  md5sum=$(cat "$md5_file" | awk '{ print $1 }')

  # 计算本地 hexagon.tar 文件的 MD5 值
  local_md5=$(md5sum "$pkg_file" | awk '{ print $1 }')

  # 比较 MD5 值并返回结果
  if [ "$md5sum" == "$local_md5" ]; then
    return 1
  else
    return 0
  fi
}

function check_qrl_sdk_package() {
  QRL_SDK_NAME="hover_drone_sdk"
  QRL_SDK_PKG="${QRL_SDK_NAME}.tar.gz"
  QRL_SDK_PATH="${HOVER_SDK_ROOT}/qrl_sdk/${QRL_SDK_NAME}"

  if [ ! -d ${HOVER_SDK_ROOT}/qrl_sdk ]; then
    mkdir -p ${HOVER_SDK_ROOT}/qrl_sdk
  fi
  cd ${HOVER_SDK_ROOT}/qrl_sdk

  ################### qrl sdk #################
  ## check and update sdk
  if [ ! -e ${QRL_SDK_PKG} ]; then
    echo "The QRL SDK does not exist, will be updated."
    rm -rf ${QRL_SDK_PATH}
    wget -c "${PKG_DOWNLOAD_URL}/${QRL_SDK_PKG}" --http-user=jenkins --http-password=00@Wuxian --auth-no-challenge --connect-timeout=20 --tries=3
  fi
  if [ -e ${QRL_SDK_PKG} ]; then
    rm -rf ${QRL_SDK_PKG}.md5
    wget -q -c "${PKG_DOWNLOAD_URL}/${QRL_SDK_PKG}.md5" --http-user=jenkins --http-password=00@Wuxian --auth-no-challenge --timeout=3 --tries=1
    check_package_md5 ${QRL_SDK_PKG}.md5 ${QRL_SDK_PKG}
    result=$?
    if [ $result -eq 0 ]; then
      echo "New version of QRL SDK detected, will be updated."
      rm -rf ${QRL_SDK_PATH} ${QRL_SDK_PKG}
      wget -c "${PKG_DOWNLOAD_URL}/${QRL_SDK_PKG}" --http-user=jenkins --http-password=00@Wuxian --auth-no-challenge --connect-timeout=20 --tries=3
    fi
  fi

  ## check and install sdk
  if [ ! -d ${QRL_SDK_PATH} ] && [ -e ${QRL_SDK_PKG} ]; then
    mkdir -p ${QRL_SDK_PATH}

    ## install sdk.
    echo "Installing QRL SDK..."
    tar -zxvf ${QRL_SDK_PKG} -C ${QRL_SDK_PATH}
  fi

  if [ ! -e "${QRL_SDK_PATH}" ]; then
    echo "[ERROR] ${QRL_SDK_PATH} not existed!"
    exit 1
  fi
}


# install sdks
check_qrl_sdk_package

cd ${PROJECT_ROOT}

# Setup SDKs successfully
echo "Setup SDK environment Done."