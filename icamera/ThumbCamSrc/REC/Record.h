#ifndef _MM_RECORD_H_
#define _MM_RECORD_H_

#ifdef __cplusplus
extern "C" {
#endif
     /* 初始化 */
	int REC_Init(void);

    /* 反初始化 */
    void REC_Exit(void);
    
    /* 开始录像 */
    int REC_Start (int record_type, int bH265);
	
    /* 停止录像 */
    int REC_Stop ();
	
	int REC_Destory ();
	
	int REC_Create ();
    
#ifdef __cplusplus
}
#endif
#endif
