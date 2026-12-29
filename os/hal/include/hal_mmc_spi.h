/*
    ChibiOS - Copyright (C) 2006..2018 Giovanni Di Sirio

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

/**
 * @file    hal_mmc_spi.h
 * @brief   MMC over SPI driver header.
 *
 * @addtogroup MMC_SPI
 * @{
 */

#ifndef HAL_MMC_SPI_H
#define HAL_MMC_SPI_H

#if (HAL_USE_MMC_SPI == TRUE) || defined(__DOXYGEN__)

/*===========================================================================*/
/* Driver constants.                                                         */
/*===========================================================================*/

/* Overridable per board: with no card on the bus each of these iterations costs a
 * stuck-frame timeout (SPIv3 aborts after SPI_LLD_WAIT_COMPLETE_TIMEOUT_MS), so the
 * defaults turn a card-less probe into minutes of SPI traffic. Boards with a card-less
 * bench can shrink the ladder without touching every other MMC_SPI board. */
#if !defined(MMC_CMD0_RETRY) || defined(__DOXYGEN__)
#define MMC_CMD0_RETRY                  10U
#endif
#if !defined(MMC_CMD1_RETRY) || defined(__DOXYGEN__)
#define MMC_CMD1_RETRY                  100U
#endif
#if !defined(MMC_ACMD41_RETRY) || defined(__DOXYGEN__)
#define MMC_ACMD41_RETRY                100U
#endif
#if !defined(MMC_WAIT_DATA) || defined(__DOXYGEN__)
#define MMC_WAIT_DATA                   10000U
#endif
/* Bytes to poll for the data token (0xFE) after a read command has been
 * accepted, at the data clock. This is a TIME window, not a retry count: one
 * polled byte is a single SPI frame (at 12 MHz ~0.7 us), while a card's read
 * access latency after CMD17/18 is typically hundreds of microseconds. Keep
 * it separate from MMC_WAIT_DATA so a board that shrinks the connect/CxD
 * probe ladder for fast card-less failures does not shrink the data wait too
 * (epicECUv1: 100 bytes at 12 MHz = ~67 us, shorter than most cards answer). */
#if !defined(MMC_DATA_TOKEN_WAIT) || defined(__DOXYGEN__)
#define MMC_DATA_TOKEN_WAIT             10000U
#endif

/**
 * @brief   Size of the buffer to be supplied to the driver.
 * @note    The buffer is meant to be non-cacheable on platforms with
 *          data cache.
 */
#define MMC_BUFFER_SIZE                 16U

/*===========================================================================*/
/* Driver pre-compile time settings.                                         */
/*===========================================================================*/

/**
 * @name    MMC_SPI configuration options
 * @{
 */
/**
 * @brief   Timeout before assuming a failure while waiting for card idle.
 * @note    Time is in milliseconds.
 */
#if !defined(MMC_IDLE_TIMEOUT_MS) || defined(__DOXYGEN__)
#define MMC_IDLE_TIMEOUT_MS             1000
#endif

/**
 * @brief   Timeout waiting for the card's busy line to release after a block write.
 * @note    Time is in milliseconds. The SD spec allows up to 250 ms of programming
 *          busy per write, and cards doing internal garbage collection pause for
 *          seconds. Kept separate from MMC_IDLE_TIMEOUT_MS because boards also use
 *          that one as the fast-fail probe timeout (a card-less bus polls busy for
 *          the whole timeout, multiplied by the connect ladder).
 */
#if !defined(MMC_WRITE_TIMEOUT_MS) || defined(__DOXYGEN__)
#define MMC_WRITE_TIMEOUT_MS            MMC_IDLE_TIMEOUT_MS
#endif

/* Number of retries of a failed block write (data-response token rejected or
 * mis-read). The write is repeated from the first block, which is idempotent. */
#if !defined(MMC_WRITE_RETRIES) || defined(__DOXYGEN__)
#define MMC_WRITE_RETRIES               3
#endif

/**
 * @brief   Mutual exclusion on the SPI bus.
 */
#if !defined(MMC_USE_MUTUAL_EXCLUSION) || defined(__DOXYGEN__)
#define MMC_USE_MUTUAL_EXCLUSION        TRUE
#endif
/** @} */

/*===========================================================================*/
/* Derived constants and error checks.                                       */
/*===========================================================================*/

#if (HAL_USE_SPI == FALSE) || (SPI_USE_WAIT == FALSE)
#error "MMC_SPI driver requires HAL_USE_SPI and SPI_USE_WAIT"
#endif

#if (MMC_USE_MUTUAL_EXCLUSION == TRUE) && (SPI_USE_MUTUAL_EXCLUSION == FALSE)
#error "MMC_USE_MUTUAL_EXCLUSION requires SPI_USE_MUTUAL_EXCLUSION"
#endif

/*===========================================================================*/
/* Driver data structures and types.                                         */
/*===========================================================================*/

/**
 * @brief   Type of a MMC/SD over SPI driver configuration structure.
 */
typedef struct {
  /**
   * @brief SPI driver associated to this MMC driver.
   */
  SPIDriver                             *spip;
  /**
   * @brief SPI low speed configuration used during initialization.
   */
  const SPIConfig                       *lscfg;
  /**
   * @brief SPI high speed configuration used during transfers.
   */
  const SPIConfig                       *hscfg;
} mmc_spi_config_t;

/**
 * @brief   Legacy name for compatibility.
 * @deprecated
 */
typedef mmc_spi_config_t MMCConfig;

/**
 * @brief   @p MMCDriver specific methods.
 */
#define __mmc_driver_methods                                                \
  _mmcsd_block_device_methods

/**
 * @extends MMCSDBlockDeviceVMT
 *
 * @brief   @p MMCDriver virtual methods table.
 */
struct mmc_spi_driver_vmt {
  __mmc_driver_methods
};

/**
 * @extends MMCSDBlockDevice
 *
 * @brief   Structure representing a MMC/SD over SPI driver.
 */
typedef struct {
  /**
   * @brief   Virtual Methods Table.
   */
  const struct mmc_spi_driver_vmt       *vmt;
  _mmcsd_block_device_data
  /**
   * @brief   Current configuration data.
   */
  const mmc_spi_config_t                *config;
  /**
   * @brief   Addresses use blocks instead of bytes.
   */
  bool                                  block_addresses;
  /**
   * @brief   Pointer to an un-cacheable buffer of size @p MMC_BUFFER_SIZE.
   */
  uint8_t                               *buffer;
} mmc_spi_driver_t;

/**
 * @brief   Legacy name for compatibility.
 * @deprecated
 */
typedef mmc_spi_driver_t MMCDriver;

/*===========================================================================*/
/* Driver macros.                                                            */
/*===========================================================================*/

/**
 * @name    Macro Functions
 * @{
 */
/**
 * @brief   Returns the card insertion status.
 * @note    This macro wraps a low level function named
 *          @p sdc_lld_is_card_inserted(), this function must be
 *          provided by the application because it is not part of the
 *          SDC driver.
 *
 * @param[in] mmcp      pointer to the @p MMCDriver object
 * @return              The card state.
 * @retval false        card not inserted.
 * @retval true         card inserted.
 *
 * @api
 */
#define mmcIsCardInserted(mmcp) mmc_lld_is_card_inserted(mmcp)

/**
 * @brief   Returns the write protect status.
 *
 * @param[in] mmcp      pointer to the @p MMCDriver object
 * @return              The card state.
 * @retval false        card not inserted.
 * @retval true         card inserted.
 *
 * @api
 */
#define mmcIsWriteProtected(mmcp) mmc_lld_is_write_protected(mmcp)
/** @} */

/*===========================================================================*/
/* External declarations.                                                    */
/*===========================================================================*/

#ifdef __cplusplus
extern "C" {
#endif
  void mmcInit(void);
  void mmcObjectInit(MMCDriver *mmcp, uint8_t *buffer);
  msg_t mmcStart(MMCDriver *mmcp, const MMCConfig *config);
  void mmcStop(MMCDriver *mmcp);
  bool mmcConnect(MMCDriver *mmcp);
  bool mmcDisconnect(MMCDriver *mmcp);
  bool mmcStartSequentialRead(MMCDriver *mmcp, uint32_t startblk);
  bool mmcSequentialRead(MMCDriver *mmcp, uint8_t *buffer);
  bool mmcStopSequentialRead(MMCDriver *mmcp);
  bool mmcStartSequentialWrite(MMCDriver *mmcp, uint32_t startblk);
  bool mmcSequentialWrite(MMCDriver *mmcp, const uint8_t *buffer);
  bool mmcStopSequentialWrite(MMCDriver *mmcp);
  bool mmcSync(MMCDriver *mmcp);
  bool mmcGetInfo(MMCDriver *mmcp, BlockDeviceInfo *bdip);
  bool mmcErase(MMCDriver *mmcp, uint32_t startblk, uint32_t endblk);
  bool mmc_lld_is_card_inserted(MMCDriver *mmcp);
  bool mmc_lld_is_write_protected(MMCDriver *mmcp);
#ifdef __cplusplus
}
#endif

#endif /* HAL_USE_MMC_SPI == TRUE */

#endif /* HAL_MMC_SPI_H */

/** @} */
