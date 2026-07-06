/*******************************************************************************
* File Name:   main.c
*
* Description: This is the source code for the T2G MCU CAN FD loop back mode example 
* for ModusToolbox.
*
* Related Document: See README.md
*
*******************************************************************************
* (c) 2026, Infineon Technologies AG, or an affiliate of Infineon
* Technologies AG. All rights reserved.
* This software, associated documentation and materials ("Software") is
* owned by Infineon Technologies AG or one of its affiliates ("Infineon")
* and is protected by and subject to worldwide patent protection, worldwide
* copyright laws, and international treaty provisions. Therefore, you may use
* this Software only as provided in the license agreement accompanying the
* software package from which you obtained this Software. If no license
* agreement applies, then any use, reproduction, modification, translation, or
* compilation of this Software is prohibited without the express written
* permission of Infineon.
*
* Disclaimer: UNLESS OTHERWISE EXPRESSLY AGREED WITH INFINEON, THIS SOFTWARE
* IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
* INCLUDING, BUT NOT LIMITED TO, ALL WARRANTIES OF NON-INFRINGEMENT OF
* THIRD-PARTY RIGHTS AND IMPLIED WARRANTIES SUCH AS WARRANTIES OF FITNESS FOR A
* SPECIFIC USE/PURPOSE OR MERCHANTABILITY.
* Infineon reserves the right to make changes to the Software without notice.
* You are responsible for properly designing, programming, and testing the
* functionality and safety of your intended application of the Software, as
* well as complying with any legal requirements related to its use. Infineon
* does not guarantee that the Software will be free from intrusion, data theft
* or loss, or other breaches ("Security Breaches"), and Infineon shall have
* no liability arising out of any Security Breaches. Unless otherwise
* explicitly approved by Infineon, the Software may not be used in any
* application where a failure of the Product or any consequences of the use
* thereof can reasonably be expected to result in personal injury.
*******************************************************************************/

/*******************************************************************************
* Header Files
*******************************************************************************/

#include <stdio.h>
#include "cy_pdl.h"
#include "cycfg.h"
#include "cybsp.h"
#include "cy_retarget_io.h"

/******************************************************************************
* Macros
*******************************************************************************/
/* CAN mode definition */
#define CAN_FD_MODE             (1u)

/* Set the example CAN mode */
#define USE_CAN_MODE            CAN_FD_MODE

/* CAN channel number */

/*For TRAVEO T2G family Cluster series*/
#if defined CY_DEVICE_TVIIC2D6M 
#define CAN_HW_CHANNEL          (1u)
#define CAN_BUFFER_INDEX        (0u)

/* CAN data length code, frame has 8 data bytes in this example */
#define CAN_DLC                 (8u)
#define NON_ISO_OPERATION       (0u)
#else

/*For TRAVEO T2G family body high CYT4BF, CYT6BJ and body entry CYT2BL series*/
#define CAN_HW_CHANNEL          (2u)
#define CAN_BUFFER_INDEX        (0u)

/* CAN data length code, frame has 8 data bytes in this example */
#define CAN_DLC                 (8u)
#endif

#define LED_DELAY_MS            (100u)

/* Power up time for MRAM recommended for 25 MHz CPU clock */
#define POWER_UP_TIME           (6u)

/*******************************************************************************
* Function Prototypes
*******************************************************************************/
/* canfd interrupt handler */
void isr_canfd (void);

/* canfd frame receive callback */
void canfd_rx_callback(bool rxFIFOMsg, uint8_t msgBufOrRxFIFONum, cy_stc_canfd_rx_buffer_t* basemsg);

/* button press interrupt handler */
void isr_button (void);

/*******************************************************************************
* Global Variables
*******************************************************************************/
/* This structure initializes the CAN FD interrupt for the NVIC */
cy_stc_sysint_t canfd_irq_cfg =
{
    .intrSrc  = (cy_sysint_int_src_t)((NvicMux2_IRQn << CY_SYSINT_INTRSRC_MUXIRQ_SHIFT) | CANFD_IRQ_0), /* Source of interrupt signal */
    .intrPriority = 1U, /* Interrupt priority */
};

/* This structure initializes the button interrupt for the NVIC */
cy_stc_sysint_t button_intr_config =
{
    .intrSrc  = (cy_sysint_int_src_t)((NvicMux2_IRQn << CY_SYSINT_INTRSRC_MUXIRQ_SHIFT) | CYBSP_USER_BTN_IRQ),
    .intrPriority = 0U,
};

/* This is a shared context structure, unique for each canfd channel */
cy_stc_canfd_context_t canfd_context; 

/* Variable which holds the button pressed status */
bool ButtonIntrFlag = false;

/* Array to store the data bytes of the CAN FD frame */
uint32_t canfd_dataBuffer[] = 
{
    [CANFD_DATA_0] = 0x04030201U,
    [CANFD_DATA_1] = 0x08070605U,
};

/* For Body high and cluster devices MTB-HAL (COMPONENT_MTB_HAL) is used for cy_retarget_io_init() function initialization */
#if defined (CY_DEVICE_TVIIBH8M) || defined (CY_DEVICE_TVIIBH4M) || defined (CY_DEVICE_TVIIBH16M) || defined (CY_DEVICE_TVIIC2D6M) 
/* For the Retarget -IO (Debug UART) usage */
static cy_stc_scb_uart_context_t    UART_context;        
static mtb_hal_uart_t               UART_hal_obj;           
#endif
/*******************************************************************************
* Function Definitions
*******************************************************************************/


/*******************************************************************************
* Function Name: main
*********************************************************************************
* Summary:
* This is the main function. It initializes the CAN FD channel, CAN FD block's MRAM 
* and interrupt. The USER LED is also initialized. The main loop
* checks for the button pressed interrupt flag and when it is set, a CAN FD frame
* is sent. Once the CAN FD frame is received, the USER LED1 
* turns ON and the received data is logged over serial terminal.
* 
* Parameters:
*  none
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t result;
    cy_en_canfd_status_t status;

    /* Initialize the device and board peripherals */
    result = cybsp_init() ;
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Enable global interrupts */
    __enable_irq();

    #if defined (CY_DEVICE_TVIIBH8M) || defined (CY_DEVICE_TVIIBH4M) || defined (CY_DEVICE_TVIIBH16M) || defined (CY_DEVICE_TVIIC2D6M) 
    /* Debug UART init */
    result = (cy_rslt_t)Cy_SCB_UART_Init(UART_HW, &UART_config, &UART_context);

    /* UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    Cy_SCB_UART_Enable(UART_HW);

    /* Setup the HAL UART */
    result = mtb_hal_uart_setup(&UART_hal_obj, &UART_hal_config, &UART_context, NULL);

    /* HAL UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    result = cy_retarget_io_init(&UART_hal_obj);

    /* HAL retarget_io init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }
    #endif

    /* For body entry CYT2BL series, CY-HAL (CY_USING_HAL) is used for cy_retarget_io_init() function initialization*/
    #if defined CY_DEVICE_TVIIBE
    cy_retarget_io_init(CYBSP_DEBUG_UART_TX, CYBSP_DEBUG_UART_RX, CY_RETARGET_IO_BAUDRATE);
    #endif

    printf("\x1b[2J\x1b[;H");
    printf("===============================================================\r\n");
    printf("CAN FD Internal loopback example\r\n");
    printf("===============================================================\r\n\n");
    printf("===============================================================\r\n");

    /* Hook the interrupt service routine and enable the interrupt */
    (void) Cy_SysInt_Init(&canfd_irq_cfg, &isr_canfd);
    Cy_SysInt_Init(&button_intr_config, isr_button);
    NVIC_EnableIRQ(NvicMux2_IRQn);

    /* Enable the CAN FD block MRAM */
    Cy_CANFD_EnableMRAM(CANFD_HW, (1U << CANFD_CHANNEL_NUM), POWER_UP_TIME);

    /* Initialize CAN FD */
    status = Cy_CANFD_Init(CANFD_HW, CAN_HW_CHANNEL, &CANFD_config, &canfd_context);
    if (status != CY_CANFD_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Configure internal loopback mode (must be done while INIT+CCE are set,
     * which is the case right after Cy_CANFD_Init) */
    status = Cy_CANFD_ConfigChangesEnable(CANFD_HW, CAN_HW_CHANNEL);
    if (status != CY_CANFD_SUCCESS)
    {
        CY_ASSERT(0);
    }
    Cy_CANFD_TestModeConfig(CANFD_HW, CAN_HW_CHANNEL, CY_CANFD_TEST_MODE_INTERNAL_LOOP_BACK);
    printf("Internal loopback mode enabled\r\n");

    /* Exit configuration mode to start CAN FD operation */
    status = Cy_CANFD_ConfigChangesDisable(CANFD_HW, CAN_HW_CHANNEL);
    if (status != CY_CANFD_SUCCESS)
    {
        CY_ASSERT(0);
    }
    printf("Press USER BTN to send a CAN FD message\r\n\r\n");

    /* Assign the user defined data buffer to CAN FD data area */
    CANFD_txBuffer_0.data_area_f = canfd_dataBuffer;

for (;;)
    {
        if (ButtonIntrFlag == true)
        {
            ButtonIntrFlag = false;

            /* Sending CAN FD frame (loopback) */
            status = Cy_CANFD_UpdateAndTransmitMsgBuffer(CANFD_HW,
                                                         CAN_HW_CHANNEL,
                                                         &CANFD_txBuffer_0,
                                                         CAN_BUFFER_INDEX,
                                                         &canfd_context);
        }
    }
}

/*******************************************************************************
* Function Name: isr_button
********************************************************************************
* Summary:
* This is the callback function for button press
*
* Parameters:
*    None
*    
*******************************************************************************/
void isr_button (void)
{
    uint32_t intStatus = 0;

    /* If user button falling edge detected */
    intStatus = Cy_GPIO_GetInterruptStatusMasked(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN);
    if (intStatus != 0ul)
    {
        /* Set button interrupt flag */
        ButtonIntrFlag = true;
        /* Clears the triggered pin interrupt */
        Cy_GPIO_ClearInterrupt(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN);
    }
}

/*******************************************************************************
* Function Name: isr_canfd
********************************************************************************
* Summary:
* This is the interrupt handler function for the canfd interrupt.
*
* Parameters:
*  none
*    
*
*******************************************************************************/
void isr_canfd(void)
{
    /* Just call the IRQ handler with the current channel number and context */
    Cy_CANFD_IrqHandler(CANFD_HW, CAN_HW_CHANNEL, &canfd_context);
}

/*******************************************************************************
* Function Name: canfd_rx_callback
********************************************************************************
* Summary:
* This is the callback function for canfd reception
*
* Parameters:
*    rxFIFOMsg                      Message was received in Rx FIFO (0/1)
*    msgBufOrRxFIFONum              RxFIFO number of the received message
*    basemsg                        Message buffer
*
*******************************************************************************/  
void canfd_rx_callback (bool                        rxFIFOMsg, 
                        uint8_t                     msgBufOrRxFIFONum, 
                        cy_stc_canfd_rx_buffer_t*   basemsg)
{
    /* Array to hold the data bytes of the CAN FD frame */
    uint8_t canfd_data_buffer[CAN_DLC];
    /* Variable to hold the data length code of the CAN FD frame */
    int canfd_dlc;
    /* Variable to hold the Identifier of the CAN FD frame */
    int canfd_id;

    /* Message was received in Rx FIFO */
    if (rxFIFOMsg == true)
    {
        /* Checking whether the frame received is a data frame */
        if(CY_CANFD_RTR_DATA_FRAME == basemsg->r0_f->rtr) 
        {
            /* Get the CAN DLC and ID from received message */
            canfd_dlc = basemsg->r1_f->dlc;
            canfd_id  = basemsg->r0_f->id;
            /* Print the received message by UART */
            printf("%d bytes received from Node-%d with identifier %d\r\n\r\n", 
                                                        canfd_dlc,
                                                        canfd_id,
                                                        canfd_id);
            memcpy(canfd_data_buffer, basemsg->data_area_f, canfd_dlc);
            printf("Rx Data : ");
            for (uint8_t msg_idx = 0; msg_idx < canfd_dlc ; msg_idx++)
            {
                printf(" %d ", canfd_data_buffer[msg_idx]);
            }
            printf("\r\n\r\n");

            /* Turn ON USER LED1 on successful reception of CAN FD message */
            Cy_GPIO_Inv(CYBSP_USER_LED1_PORT, CYBSP_USER_LED1_PIN); 
            Cy_SysLib_Delay(LED_DELAY_MS); 
            Cy_GPIO_Inv(CYBSP_USER_LED1_PORT, CYBSP_USER_LED1_PIN);  

        }
    }
    /* These parameters are not used in this snippet */
    (void)msgBufOrRxFIFONum;
}

/* [] END OF FILE */

