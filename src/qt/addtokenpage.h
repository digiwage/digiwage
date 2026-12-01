#ifndef BITCOIN_QT_ADDTOKENPAGE_H
#define BITCOIN_QT_ADDTOKENPAGE_H

#include <QDialog>
class Token;
class WalletModel;
class ClientModel;

namespace Ui {
class AddTokenPage;
}

class AddTokenPage : public QDialog
{
    Q_OBJECT

public:
    explicit AddTokenPage(QWidget *parent = 0);
    ~AddTokenPage();
    void clearAll();
    void setModel(WalletModel *_model);
    void setClientModel(ClientModel *clientModel);
    //! Pre-fill the contract address and look up its name/symbol/decimals, as if the
    //! user had typed it in. Used when offering to add a just-deployed token contract.
    void setContractAddress(const QString &address);

private Q_SLOTS:
    void on_clearButton_clicked();
    void on_confirmButton_clicked();
    void on_addressChanged();
    void on_updateConfirmButton();
    void on_zeroBalanceAddressToken(bool enable);

Q_SIGNALS:

private:
    Ui::AddTokenPage *ui;
    Token *m_tokenABI;
    WalletModel* m_model;
    ClientModel* m_clientModel;
    bool m_validTokenAddress;
};

#endif // BITCOIN_QT_ADDTOKENPAGE_H
